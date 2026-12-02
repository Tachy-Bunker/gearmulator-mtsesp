#include "microcontroller.h"

#include "libMTSClient.h"

#include <algorithm>
#include <cmath>

namespace virusLib
{
using namespace synthLib;

MtsClient::MtsClient() : m_client(MTS_RegisterClient(), MTS_DeregisterClient) {}

void MtsClient::parse(const uint8_t* data, int length)
{
	std::lock_guard lock(m_localTableMutex);
	MTS_ParseMIDIDataU(get(), data, length);
}

std::string MtsClient::status() const
{
	std::lock_guard lock(m_localTableMutex);
	if (!get()) return "MTS-ESP client unavailable";
	const auto* scale = MTS_GetScaleName(get());
	std::string result = MTS_HasMaster(get()) ? "Master connected" :
		MTS_HasReceivedMTSSysEx(get()) ? "Local MIDI tuning" : "Waiting for master";
	if (scale && *scale) result += std::string(" - ") + scale;
	if (MTS_Client_ShouldUpdateLibrary(get())) result += " (libMTS update available)";
	return result;
}

void Microcontroller::enableMts(std::shared_ptr<MtsClient> client)
{
	std::lock_guard lock(m_mutex);
	m_mts = std::move(client);
	m_wheel.fill(8192);
}

bool Microcontroller::parseTuningSysex(const SysexBuffer& data, const SMidiEvent& tick)
{
	if (!m_mts || data.size() < 7 || data.front() != 0xf0 || data.back() != 0xf7 ||
		(data[1] != 0x7e && data[1] != 0x7f) || data[3] != 8)
		return false;

	std::lock_guard lock(m_mutex);
	m_mts->parse(data.data(), static_cast<int>(data.size()));
	updateTuning(tick);
	return true;
}

void Microcontroller::updateTuning(const SMidiEvent& tick)
{
	if (!m_mts)
		return;
	std::lock_guard lock(m_mutex);
	// Preparing the copies before the first note also keeps a held chord alive when the master connects or leaves.
	const bool active = m_mts->mode != MtsClient::Mode::Off;
	const auto limit = m_mts->partsPerSound.load();
	if (active != m_tuningActive || (active && limit != m_partsPerSound))
	{
		m_tuningActive = active;
		m_partsPerSound = limit;
		if (active)
			queueTuningLayout();
		else
		{
			m_nextTuningPreset = -2;
			m_parts.fill({});
			if (m_globalSettings[PLAY_MODE] == PlayModeSingle)
				sendPreset(SINGLE, m_singleEditBuffer);
			else
			{
				sendPreset(0, m_multiEditBuffer, true);
				for (uint8_t p = 0; p < getPartCount(); ++p)
					sendPreset(p, m_singleEditBuffers[p]);
			}
			// Firmware remembers each MIDI channel's bender across preset changes. Return
			// it to the performer's wheel position before native voices use it again.
			for (uint8_t channel = 0; channel < 16; ++channel)
			{
				auto event = tick;
				event.a = 0xb0 | channel;
				event.b = 120;
				event.c = 0;
				emitMidi(event);
				event.b = 64;
				event.c = m_pedal[channel] ? 127 : 0;
				emitMidi(event);
				event.a = 0xe0 | channel;
				event.b = m_wheel[channel] & 127;
				event.c = m_wheel[channel] >> 7;
				emitMidi(event);
			}
		}
	}
	if (active && !presetWriteInProgress())
		for (uint8_t p = 0; p < getPartCount(); ++p)
			if (m_parts[p].key >= 0)
				tunePart(p, tick);
}

void Microcontroller::queueTuningLayout()
{
	m_pendingPresetWrites.clear();
	m_parts.fill({});
	m_keyOrder = {};
	const bool single = m_globalSettings[PLAY_MODE] == PlayModeSingle;
	std::array<int, 16> owners{};
	size_t count = 0;
	for (uint8_t p = 0; p < getPartCount(); ++p)
	{
		if (single ? p == 0 : (m_multiEditBuffer[MD_PART_STATE + p] & (1 << MD_PART_ENABLE)) != 0)
		{
			m_parts[p].owner = p;
			const auto& patch = single ? m_singleEditBuffer : m_singleEditBuffers[p];
			const auto inputMode = getPresetVersion(patch) <= C ? patch[101] : patch[3 * 128 + 124];
			// Static and To Effects process the input even without a MIDI note.
			// Keep one signal path per enabled logical part.
			if (inputMode < 2)
				owners[count++] = p;
		}
	}
	size_t next = 0;
	for (auto& part : m_parts)
		if (part.owner < 0 && count && next < count * (m_partsPerSound - 1))
			part.owner = owners[next++ % count];
	m_nextTuningPreset = -1;
}

void Microcontroller::writeNextTuningPreset()
{
	const bool single = m_globalSettings[PLAY_MODE] == PlayModeSingle;
	if (m_nextTuningPreset == -1)
	{
		auto multi = m_multiEditBuffer;
		for (uint8_t p = 0; p < getPartCount(); ++p)
		{
			const int owner = m_parts[p].owner;
			if (owner < 0)
			{
				multi[MD_PART_STATE + p] = 0;
				continue;
			}
			for (int field = MD_PART_BANK_NUMBER; field <= MD_PART_STATE; field += 16)
				multi[field + p] = m_multiEditBuffer[field + owner];
			multi[MD_PART_MIDI_CHANNEL + p] = p;
			multi[MD_PART_LOW_KEY + p] = 0;
			multi[MD_PART_HIGH_KEY + p] = 127;
			if (single)
			{
				multi[MD_PART_STATE + p] = 1 << MD_PART_ENABLE | 1 << MD_PART_HOLD_PEDAL_ENABLE | 1 << MD_PART_MIDI_VOLUME_ENABLE;
				multi[MD_PART_VOLUME + p] = multi[MD_PART_TRANSPOSE + p] = multi[MD_PART_DETUNE + p] = 64;
				multi[MD_PART_OUTPUT_SELECT + p] = 1;
			}
		}
		transmitPreset(0, multi, true);
		m_nextTuningPreset = 0;
		return;
	}
	const int p = m_nextTuningPreset++;
	const int owner = m_parts[p].owner;
	if (owner >= 0)
	{
		auto patch = single ? m_singleEditBuffer : m_singleEditBuffers[owner];
		// The physical bender is reserved for tuning. The logical patch retains its performance range.
		patch[128 + 26] = 112;
		patch[128 + 27] = 16;
		patch[128 + 28] = 0;
		transmitPreset(static_cast<uint8_t>(p), patch, false);
	}
	if (m_nextTuningPreset >= static_cast<int>(getPartCount()))
		m_nextTuningPreset = -2;
}

void Microcontroller::emitMidi(const SMidiEvent& event)
{
	for (auto& queue : m_midiQueues)
		queue.add(event);
}

void Microcontroller::tunePart(uint8_t p, const SMidiEvent& time)
{
	auto& part = m_parts[p];
	const bool single = m_globalSettings[PLAY_MODE] == PlayModeSingle;
	const auto& patch = single ? m_singleEditBuffer : m_singleEditBuffers[part.owner];
	const int wheel = m_wheel[part.channel] - 8192;
	const int range = wheel >= 0 ? patch[128 + 26] - 64 : 64 - patch[128 + 27];
	if (m_mts->mode == MtsClient::Mode::Continuous)
		part.offset = MTS_RetuningInSemitones(m_mts->get(), static_cast<char>(part.key), static_cast<signed char>(part.channel));
	const double semis = part.offset;
	if (!std::isfinite(semis))
		return;
	const double offset = semis + part.key - part.outputKey + range * wheel / 8192.0;
	const int bend = std::clamp(static_cast<int>(std::lround(8192 + std::clamp(offset, -48.0, 48.0) * (8192.0 / 48))), 0, 16383);
	if (part.bend == bend)
		return;
	auto event = time;
	event.a = 0xe0 | p;
	event.b = bend & 127;
	event.c = bend >> 7;
	emitMidi(event);
	part.bend = bend;
}

void Microcontroller::routeTunedMidi(const SMidiEvent& event)
{
	const int status = event.a & 0xf0, channel = event.a & 15;
	const bool single = m_globalSettings[PLAY_MODE] == PlayModeSingle;
	const bool on = status == 0x90 && event.c != 0;
	const bool off = status == 0x80 || (status == 0x90 && event.c == 0);
	auto& order = m_keyOrder[channel][event.b & 127];
	uint32_t ticket = 0;
	if (on)
		ticket = ++order.started;
	if (off)
	{
		if (order.finished == order.started)
			return;
		ticket = ++order.finished;
	}
	if (on && MTS_ShouldFilterNote(m_mts->get(), event.b, static_cast<signed char>(channel)))
		return;
	if (status == 0xe0)
		m_wheel[channel] = (event.c << 7) | event.b;
	if (status == 0xb0 && (event.b == 120 || event.b == 123))
		for (auto& key : m_keyOrder[channel])
			key.finished = key.started;
	if (status == 0xb0 && event.b == 121)
	{
		m_pedal[channel] = false;
		m_wheel[channel] = 8192;
	}
	if (status == 0xb0 && event.b == 64)
		m_pedal[channel] = event.c >= 64;

	for (int owner = 0; owner < static_cast<int>(getPartCount()); ++owner)
	{
		if (m_parts[owner].owner != owner || channel != static_cast<int>(single ? m_globalSettings[GLOBAL_CHANNEL] : getPartMidiChannel(owner)))
			continue;
		const bool holdEnabled = single || (m_multiEditBuffer[MD_PART_STATE + owner] & (1 << MD_PART_HOLD_PEDAL_ENABLE));
		int selected = -1;
		for (uint8_t p = 0; p < getPartCount(); ++p)
		{
			auto& part = m_parts[p];
			if (part.owner != owner)
				continue;
			if (on || off)
			{
				if (off && (!part.pressed || part.key != event.b || part.ticket != ticket))
					continue;
				if (on && (part.pressed || part.sustained))
					continue;
				// Scan from the first physical channel on each attack. A released
				// melody part can be used again while the chord stays on its parts.
				selected = p;
				break;
			}
			if (status == 0xe0)
			{
				if (part.key >= 0) tunePart(p, event);
				continue;
			}
			if (status == 0xa0 && !isPolyPressureForPageBEnabled() && part.key != event.b)
				continue;
			auto output = event;
			output.a = status | p;
			if (status == 0xa0 && !isPolyPressureForPageBEnabled())
				output.b = static_cast<uint8_t>(part.outputKey);
			if (status == 0xb0 && (event.b == 64 || event.b == 121) && !m_pedal[channel] && part.sustained)
			{
				part.sustained = false;
			}
			if (status == 0xb0 && (event.b == 120 || event.b == 123))
			{
				const bool wasPlaying = part.pressed || part.sustained;
				part.pressed = false;
				part.sustained = wasPlaying && event.b == 123 && m_pedal[channel] && holdEnabled;
				if (event.b == 120)
				{
					part.key = -1;
				}
			}
			emitMidi(output);
			if (status == 0xb0 && event.b == 121 && part.key >= 0)
			{
				part.bend = -1;
				tunePart(p, event);
			}
		}
		if (selected < 0)
			continue;
		auto& part = m_parts[selected];
		auto output = event;
		if (on)
		{
			if (!single && (event.b < m_multiEditBuffer[MD_PART_LOW_KEY + owner] || event.b > m_multiEditBuffer[MD_PART_HIGH_KEY + owner]))
				continue;
			part.key = event.b;
			part.channel = channel;
			const double shift = MTS_RetuningInSemitones(m_mts->get(), event.b, static_cast<signed char>(channel));
			part.offset = shift;
			part.outputKey = std::clamp(event.b + static_cast<int>(std::round(std::clamp(std::isfinite(shift) ? shift : 0.0, -127.0, 127.0))), 0, 127);
			part.ticket = ticket;
			part.pressed = true;
			part.sustained = false;
			tunePart(static_cast<uint8_t>(selected), event);
		}
		else
		{
			part.pressed = false;
			part.sustained = m_pedal[channel] && holdEnabled;
		}
		output.a = status | selected;
		output.b = static_cast<uint8_t>(part.outputKey);
		emitMidi(output);
	}
}

bool Microcontroller::editTunedParts(Page page, uint8_t part, uint8_t param, uint8_t value)
{
	if (page == PAGE_C && isMultiPartParameter(param))
	{
		if (param == PART_ENABLE || param == PART_MIDI_CHANNEL)
			queueTuningLayout();
		else if (param != PART_LOW_KEY && param != PART_HIGH_KEY)
			for (uint8_t p = 0; p < getPartCount(); ++p)
				if (m_parts[p].owner == part)
					send(page, p, param, value);
		return true;
	}
	if (page == globalSettingsPage() || page == PAGE_C)
		return false;
	// A full layout write already carries the updated edit buffers. Sending the
	// change to the new owners now would edit parts of the old firmware layout.
	if (m_nextTuningPreset == -1)
		return true;
	if (m_globalSettings[PLAY_MODE] == PlayModeSingle && (part == SINGLE || part == 0))
		part = 0;
	if (page == PAGE_B && param >= 26 && param <= 28)
		return true;
	for (uint8_t p = 0; p < getPartCount(); ++p)
		if (m_parts[p].owner == part)
		{
			if (m_rom.isTIFamily()) sendParameterChange(page, p, param, value);
			else send(page, p, param, value);
		}
	return true;
}
}
