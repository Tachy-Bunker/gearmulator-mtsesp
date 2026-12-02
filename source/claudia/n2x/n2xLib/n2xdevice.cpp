#include "n2xdevice.h"

#include "n2xhardware.h"
#include "n2xtypes.h"
#include <algorithm>
#include <cmath>

namespace n2x
{
	Device::Device(const synthLib::DeviceCreateParams& _params)
		: DspClockDevice(_params)
		, m_hardware(_params.romData, _params.romName)
		, m_state(&m_hardware, &getMidiTranslator())
	{
	}

	void Device::sendMtsMidi(synthLib::SMidiEvent event)
	{
		stampOffset(event);
		m_hardware.sendMidi(event);
	}

	int Device::tuningPitchBend(int wheel, double semitones)
	{
		// The Nord applies the pitch stick's nonlinear response to incoming MIDI too.
		// Semitones measured at 512-unit bend intervals with performance Bend Range 2.
		static constexpr std::array<double, 33> pitch{
			-3.00,-2.59,-2.22,-1.89,-1.60,-1.34,-1.11,-.915,-.75,-.602,-.475,-.365,-.28,-.192,-.124,-.062,
			0,.064,.126,.195,.282,.376,.485,.608,.756,.936,1.138,1.371,1.636,1.939,2.282,2.672,3.00
		};
		if (!semitones) return wheel;
		const auto segment = wheel / 512;
		const auto position = (wheel % 512) / 512.;
		const auto target = pitch[segment] + position * (pitch[segment + 1] - pitch[segment]) + semitones;
		const auto upper = std::upper_bound(pitch.begin(), pitch.end(), target);
		if (upper == pitch.begin()) return 0;
		if (upper == pitch.end()) return 16383;
		const auto lower = upper - 1;
		return std::min(16383, static_cast<int>(std::round(512 * ((lower - pitch.begin()) + (target - *lower) / (*upper - *lower)))));
	}

	bool Device::prepareMtsParts()
	{
		auto multi = m_state.updateAndGetMulti();
		const auto& single = m_state.getSingle(0);
		for (uint8_t p = 0; p < TuningParts; ++p)
		{
			State::copySingleToMulti(multi, single, p);
			State::setPartMidiChannel(multi, p, p);
		}
		State::setMultiParam(multi, MultiParam::BendRange, 0, 2);
		synthLib::SMidiEvent e(synthLib::MidiEventSource::Internal);
		e.sysex.assign(multi.begin(), multi.begin() + g_multiDumpSize);
		e.sysex.back() = 0xf7;
		m_hardware.sendMidi(e);
		return true;
	}

	void Device::restoreMtsParts()
	{
		auto multi = m_state.updateAndGetMulti();
		for (uint8_t p = 0; p < TuningParts; ++p)
			State::setPartMidiChannel(multi, p, p); // normal editor MIDI translation
		synthLib::SMidiEvent e(synthLib::MidiEventSource::Internal);
		e.sysex.assign(multi.begin(), multi.begin() + g_multiDumpSize);
		e.sysex.back() = 0xf7;
		m_hardware.sendMidi(e);
	}

	bool Device::mtsPatchChanged(const synthLib::SMidiEvent& e)
	{
		return State::isSingleDump(e.sysex) || State::isMultiDump(e.sysex) ||
			(e.sysex.size() > 5 && e.sysex[1] == IdClavia && e.sysex[4] == EmuSetPartCC) ||
			(e.sysex.empty() && e.source == synthLib::MidiEventSource::Editor && (e.a & 0xf0) == 0xb0);
	}

	float Device::getSamplerate() const
	{
		return g_samplerate;
	}

	bool Device::isValid() const
	{
		return m_hardware.isValid();
	}

	bool Device::getState(std::vector<uint8_t>& _state, synthLib::StateType _type)
	{
		return m_state.getState(_state);
	}

	bool Device::setState(const std::vector<uint8_t>& _state, synthLib::StateType _type)
	{
		return m_state.setState(_state);
	}

	uint32_t Device::getChannelCountIn()
	{
		return 0;
	}

	uint32_t Device::getChannelCountOut()
	{
		return 4;
	}

	void Device::getDspClocks(std::vector<dsp56k::EsxiClock*>& _clocks) const
	{
		auto& hw = const_cast<Hardware&>(m_hardware);
		_clocks.push_back(&hw.getDSPA().getPeriph().getEsaiClock());
		_clocks.push_back(&hw.getDSPB().getPeriph().getEsaiClock());
	}

	void Device::readMidiOut(std::vector<synthLib::SMidiEvent>& _midiOut)
	{
		m_hardware.getMidi().read(m_midiOutBytes);
		parseMidiOutBytes(_midiOut);

		for (const auto& midiOut : _midiOut)
		{
			if(midiOut.sysex.empty())
				LOG("TX " << HEXN(midiOut.a,2) << ' ' << HEXN(midiOut.b,2) << ' ' << HEXN(midiOut.c, 2));
			else
				LOG("TX Sysex of size " << midiOut.sysex.size());
			m_state.receive(midiOut);
		}

		// Arp Hold is not part of any dump and the firmware does not send it, the editor learns about it from here
		const auto arpHold = m_state.getArpHoldMask();
		if(arpHold != m_arpHoldMask)
		{
			m_arpHoldMask = arpHold;
			_midiOut.emplace_back(synthLib::MidiEventSource::Internal);
			_midiOut.back().sysex = State::createArpHoldSysex(arpHold);
		}
	}

	void Device::processAudio(const synthLib::TAudioInputs& _inputs, const synthLib::TAudioOutputs& _outputs, size_t _samples)
	{
		m_hardware.processAudio(_outputs, static_cast<uint32_t>(_samples), getExtraLatencySamples());
	}

	bool Device::sendMidi(const synthLib::SMidiEvent& _ev, std::vector<synthLib::SMidiEvent>& _response)
	{
		if(_ev.sysex.empty())
		{
			// drop program change messages. We do not have any valid presets in the device, this will select garbage
			if((_ev.a & 0xf0) == synthLib::M_PROGRAMCHANGE)
				return true;

			m_state.receive(_response, _ev);
			auto e = _ev;
			stampOffset(e);
			m_hardware.sendMidi(e);
		}
		else
		{
			if(m_state.receive(_response, _ev))
				return true;

			// the firmware answers a single request a while later
			if (auto matcher = State::createReplyMatcher(_ev.sysex))
				expectReply(_ev.source, std::move(matcher));

			m_hardware.sendMidi(_ev);
		}
		return true;
	}
}
