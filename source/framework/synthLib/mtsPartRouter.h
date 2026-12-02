#pragma once

#include "libMTSClient.h"
#include "midiTypes.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <string>

namespace synthLib
{
	// Each enabled physical part plays a copy of the input sound on its own
	// MIDI channel. Allocation and tuning share the same sample-timed event stream.
	class MtsPartRouter
	{
	public:
		using PitchBend = int (*)(int wheel, double tuningSemitones);
		explicit MtsPartRouter(const uint8_t parts, const double bendRange, PitchBend curve)
			: m_parts(parts), m_bendRange(bendRange), m_curve(curve) { m_wheel.fill(8192); }

		std::string status() const
		{
			std::string result = MTS_HasMaster(m_client.get()) ? "Master connected" :
				MTS_HasReceivedMTSSysEx(m_client.get()) ? "Local MIDI tuning" : "Waiting for master";
			const auto* scale = MTS_GetScaleName(m_client.get());
			if (scale && *scale) result += std::string(" - ") + scale;
			return result;
		}

		bool parse(const SysexBuffer& data)
		{
			if (data.size() < 7 || data.front() != 0xf0 || data.back() != 0xf7 ||
				(data[1] != 0x7e && data[1] != 0x7f) || data[3] != 8)
				return false;
			MTS_ParseMIDIDataU(m_client.get(), data.data(), static_cast<int>(data.size()));
			return true;
		}

		bool occupied() const
		{
			return std::any_of(m_voice.begin(), m_voice.end(), [](const auto& v) { return v.pressed || v.sustained; });
		}

		template<class Send> void reset(Send&& send)
		{
			for (uint8_t p = 0; p < m_parts; ++p)
			{
				send(SMidiEvent(MidiEventSource::Internal, 0xb0 | p, 120, 0));
				send(SMidiEvent(MidiEventSource::Internal, 0xe0 | p, 0, 64));
			}
			m_voice = {};
			m_order = {};
			m_nextPart = 0;
			m_pedal.fill(false);
			m_wheel.fill(8192);
			m_expression = {};
			m_partExpression = {};
		}

		template<class Send> void refresh(const SMidiEvent& time, Send&& send)
		{
			for (uint8_t p = 0; p < m_parts; ++p)
				if (m_voice[p].key >= 0)
				{
					m_voice[p].tuning = offset(m_voice[p]);
					tune(p, time, send);
				}
		}

		template<class Send> void route(const SMidiEvent& event, Send&& send)
		{
			const int channel = event.a & 15, status = event.a & 0xf0;
			const int key = event.b & 127;
			auto& order = m_order[channel][key];
			if (status == 0x90 && event.c)
			{
				const auto ticket = ++order.on;
				if (MTS_ShouldFilterNote(m_client.get(), key, channel))
					return;
				for (uint8_t i = 0; i < m_parts; ++i)
				{
					const auto p = static_cast<uint8_t>((m_nextPart + i) % m_parts);
					auto& v = m_voice[p];
					if (v.pressed || v.sustained) continue;
					m_nextPart = (p + 1) % m_parts;
					v.channel = channel;
					v.key = key;
					v.ticket = ticket;
					v.pressed = true;
					syncExpression(p, channel, event, send);
					v.tuning = offset(v);
					v.outputKey = std::clamp(key + static_cast<int>(std::round(v.tuning)), 0, 127);
					tune(p, event, send);
					send(SMidiEvent(event.source, 0x90 | p, v.outputKey, event.c, event.offset));
					break;
				}
				return;
			}
			if (status == 0x80 || status == 0x90)
			{
				if (order.off == order.on) return;
				const auto ticket = ++order.off;
				for (uint8_t p = 0; p < m_parts; ++p)
				{
					auto& v = m_voice[p];
					if (!v.pressed || v.channel != channel || v.key != key || v.ticket != ticket) continue;
					v.pressed = false;
					v.sustained = m_pedal[channel];
					if (!v.sustained) send(SMidiEvent(event.source, 0x80 | p, v.outputKey, event.c, event.offset));
					break;
				}
				return;
			}
			const int expression = expressionIndex(status, key);
			if (expression >= 0)
				m_expression[channel].values[expression] = status == 0xd0 ? key : event.c;
			if (status == 0xb0 && key == 121) m_expression[channel] = {};
			if (status == 0xe0)
				m_wheel[channel] = (event.c << 7) | event.b;
			if (status == 0xb0 && (key == 64 || key == 121))
				m_pedal[channel] = key == 64 && event.c >= 64;
			if (status == 0xb0 && key == 121) m_wheel[channel] = 8192;
			if (status == 0xb0 && (key == 120 || key == 123))
				for (auto& k : m_order[channel]) k.off = k.on;
			for (uint8_t p = 0; p < m_parts; ++p)
			{
				auto& v = m_voice[p];
				if (v.key < 0 || v.channel != channel) continue;
				if (expression >= 0) m_partExpression[p].values[expression] = m_expression[channel].values[expression];
				if (status == 0xb0 && key == 121) m_partExpression[p] = {};
				if (status == 0xe0) { tune(p, event, send); continue; }
				if (status == 0xb0 && (key == 64 || key == 121) && v.sustained && !m_pedal[channel])
				{
					v.sustained = false;
					send(SMidiEvent(event.source, 0x80 | p, v.outputKey, 0, event.offset));
				}
				if (status == 0xb0 && key == 64) continue;
				if (status == 0xb0 && key == 123 && m_pedal[channel])
				{
					v.sustained |= v.pressed;
					v.pressed = false;
					continue;
				}
				if (status == 0xa0 && v.key != key) continue;
				send(SMidiEvent(event.source, status | p, status == 0xa0 ? v.outputKey : key, event.c, event.offset));
				if (status == 0xb0 && (key == 120 || key == 123)) v = {};
				if (status == 0xb0 && key == 121) { v.bend = -1; tune(p, event, send); }
			}
		}
	private:
		// Copy channel expression before the attack even when the channel had no
		// assigned part when the controller arrived. Relative/RPN commands stay ordered.
		static constexpr std::array<int, 6> controllers{1, 2, 7, 10, 11, -1};
		struct Expression { std::array<int, 6> values{0, 0, 100, 64, 127, 0}; };
		static int expressionIndex(int status, int key)
		{
			if (status == 0xd0) return 5;
			if (status != 0xb0) return -1;
			const auto i = std::find(controllers.begin(), controllers.end(), key);
			return i == controllers.end() ? -1 : static_cast<int>(i - controllers.begin());
		}
		template<class Send> void syncExpression(uint8_t p, int channel, const SMidiEvent& event, Send& send)
		{
			auto& previous = m_partExpression[p];
			const auto& desired = m_expression[channel];
			for (size_t i = 0; i < controllers.size(); ++i)
			{
				if (previous.values[i] == desired.values[i]) continue;
				const auto cc = controllers[i];
				if (cc < 0) send(SMidiEvent(event.source, 0xd0 | p, desired.values[i], 0, event.offset));
				else send(SMidiEvent(event.source, 0xb0 | p, cc, desired.values[i], event.offset));
			}
			previous = desired;
		}
		struct Voice
		{
			int key = -1, outputKey = 0, channel = 0, bend = -1;
			double tuning = 0;
			uint32_t ticket = 0;
			bool pressed = false, sustained = false;
		};
		struct Order { uint32_t on = 0, off = 0; };
		double offset(const Voice& v) const
		{
			const double value = MTS_RetuningInSemitones(m_client.get(), v.key, v.channel);
			return std::isfinite(value) ? std::clamp(value, -127.0, 127.0) : 0.;
		}
		template<class Send> void tune(uint8_t p, const SMidiEvent& time, Send& send)
		{
			auto& v = m_voice[p];
			const double semis = v.key - v.outputKey + v.tuning;
			const int wheel = m_wheel[v.channel];
			const int bend = m_curve ? m_curve(wheel, semis) :
				std::clamp(static_cast<int>(std::round(wheel + 8192 * semis / m_bendRange)), 0, 16383);
			if (bend == v.bend) return;
			v.bend = bend;
			send(SMidiEvent(time.source, 0xe0 | p, bend & 127, bend >> 7, time.offset));
		}
		std::unique_ptr<MTSClient, decltype(&MTS_DeregisterClient)> m_client{MTS_RegisterClient(), MTS_DeregisterClient};
		const uint8_t m_parts;
		uint8_t m_nextPart = 0;
		const double m_bendRange;
		const PitchBend m_curve;
		std::array<Voice, 16> m_voice{};
		std::array<Expression, 16> m_expression{}, m_partExpression{};
		std::array<std::array<Order, 128>, 16> m_order{};
		std::array<bool, 16> m_pedal{};
		std::array<int, 16> m_wheel{};
	};
}
