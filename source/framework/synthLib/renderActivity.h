#pragma once

#include "midiTypes.h"
#include "audioTypes.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>

namespace synthLib
{
	// TI voices retain the oscillator increment from note-on when the firmware changes rate.
	// Keep the old stream until keyed and pedalled notes finish and the output has settled.
	class RenderActivity
	{
	public:
		void observe(const SMidiEvent& event)
		{
			if (event.type != MidiEventType::Midi || event.a >= 0xf0 || event.b >= 128)
				return;
			auto& channel = m_channels[event.a & 15];
			const auto status = event.a & 0xf0;
			auto& count = channel.keys[event.b];
			if (status == 0x90 && event.c)
			{
				if (count < std::numeric_limits<uint16_t>::max())
				{
					++count;
					++channel.pressed;
				}
				m_checkTail = true;
				m_quietFrames = 0;
			}
			else if (status == 0x80 || status == 0x90)
			{
				if (count)
				{
					--count;
					--channel.pressed;
					channel.sustained |= channel.pedal;
				}
			}
			else if (status == 0xb0)
			{
				if (event.b == 64 || event.b == 121)
				{
					channel.pedal = event.b == 64 && event.c >= 64;
					if (!channel.pedal)
						channel.sustained = false;
				}
				else if (event.b == 120 || event.b == 123)
				{
					channel.sustained = event.b == 123 && channel.pedal && (channel.pressed || channel.sustained);
					channel.keys.fill(0);
					channel.pressed = 0;
				}
			}
		}

		void observeTail(const TAudioOutputs& outputs, size_t channels, size_t frames, float hostRate)
		{
			if (!m_checkTail)
				return;
			for (const auto& channel : m_channels)
				if (channel.pressed || channel.sustained)
					return;
			for (size_t c = 0; c < channels; ++c)
			{
				if (std::any_of(outputs[c], outputs[c] + frames, [](float value) { return std::abs(value) > 0.00001f; }))
				{
					m_quietFrames = 0;
					return;
				}
			}
			m_quietFrames += frames;
			if (m_quietFrames >= static_cast<size_t>(hostRate * 0.05f))
				m_checkTail = false;
		}

		bool canChangeRate() const { return !m_checkTail; }
		float requestedRate = 0;

	private:
		struct Channel
		{
			std::array<uint16_t, 128> keys{};
			uint32_t pressed = 0;
			bool pedal = false;
			bool sustained = false;
		};
		std::array<Channel, 16> m_channels{};
		size_t m_quietFrames = 0;
		bool m_checkTail = false;
	};
}
