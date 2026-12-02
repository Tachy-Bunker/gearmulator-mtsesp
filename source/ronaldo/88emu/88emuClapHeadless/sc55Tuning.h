#pragma once

#include "libMTSClient.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <bitset>
#include <cmath>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>

namespace emu88ClapHeadless
{
	class Sc55Tuning
	{
	public:
		enum class Mode : uint8_t { Off, NoteOn, Continuous };
		Sc55Tuning() { m_ratios.fill(65536); }
		const uint32_t* data() const { return m_ratios.data(); }
		Mode mode() const { return m_mode.load(); }
		void setMode(Mode mode) { m_mode.store(mode); }
		bool firmwareReady() const { return m_firmwareReady.load(); }
		void setFirmwareReady(bool ready) { m_firmwareReady.store(ready); }
		std::string status() const
		{
			if (!firmwareReady()) return "Select a supported model and control ROM";
			const std::lock_guard lock(m_tableMutex);
			std::string text = MTS_HasMaster(m_client.get()) ? "Master connected" :
				MTS_HasReceivedMTSSysEx(m_client.get()) ? "Local MIDI tuning" : "Waiting for master";
			const auto* name = MTS_GetScaleName(m_client.get());
			if (name && *name) text += std::string(" - ") + name;
			return text;
		}

		bool accept(uint8_t status, uint8_t key, uint8_t velocity)
		{
			if((status & 0xf0) != 0x90 || velocity == 0 || mode() == Mode::Off)
				return true;
			const auto channel = static_cast<signed char>(status & 15);
			key &= 127;
			if(MTS_ShouldFilterNote(m_client.get(), key, channel))
				return false;
			const auto index = static_cast<uint16_t>(channel * 128 + key);
			if(!m_seen.test(index))
			{
				m_seen.set(index);
				m_keys[m_count++] = index;
			}
			update(index);
			return true;
		}

		bool parse(const uint8_t* bytes, uint32_t size)
		{
			if(size < 7 || bytes[0] != 0xf0 || (bytes[1] != 0x7e && bytes[1] != 0x7f) || bytes[3] != 8 || bytes[size-1] != 0xf7)
				return false;
			{
				const std::lock_guard lock(m_tableMutex);
				MTS_ParseMIDIDataU(m_client.get(), bytes, static_cast<int>(size));
			}
			refresh();
			return true;
		}

		void refresh()
		{
			const auto current = mode();
			if (current == Mode::Off && m_lastMode != current) m_ratios.fill(65536);
			m_lastMode = current;
			if (current != Mode::Continuous) return;
			for(size_t i = 0; i < m_count; ++i)
				update(m_keys[i]);
		}
	private:
		void update(uint16_t index)
		{
			const auto ratio = MTS_RetuningAsRatio(m_client.get(), static_cast<char>(index & 127), static_cast<signed char>(index >> 7));
			const double fixed = std::isfinite(ratio) ? std::clamp(ratio * 65536.0, 0.0, 4294967295.0) : 65536.0;
			m_ratios[index] = static_cast<uint32_t>(std::round(fixed));
		}
		std::unique_ptr<MTSClient, decltype(&MTS_DeregisterClient)> m_client{MTS_RegisterClient(), MTS_DeregisterClient};
		std::array<uint32_t, 16 * 128> m_ratios{};
		std::array<uint16_t, 16 * 128> m_keys{};
		std::bitset<16 * 128> m_seen;
		size_t m_count = 0;
		std::atomic<Mode> m_mode{Mode::Continuous};
		Mode m_lastMode = Mode::Continuous;
		std::atomic<bool> m_firmwareReady{true};
		mutable std::mutex m_tableMutex;
	};
}
