#pragma once

#include "libMTSClient.h"

#include <algorithm>
#include <array>
#include <bitset>
#include <cmath>
#include <cstdint>
#include <memory>

namespace emu88ClapHeadless
{
	class Sc55Tuning
	{
	public:
		Sc55Tuning() { m_ratios.fill(65536); }
		const uint32_t* data() const { return m_ratios.data(); }

		bool accept(uint8_t status, uint8_t key, uint8_t velocity)
		{
			if((status & 0xf0) != 0x90 || velocity == 0)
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
			MTS_ParseMIDIDataU(m_client.get(), bytes, static_cast<int>(size));
			refresh();
			return true;
		}

		void refresh()
		{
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
	};
}
