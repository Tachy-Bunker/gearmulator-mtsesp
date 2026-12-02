// Render two copies of the Virus C Init single and measure a tuning change during a chord.
// Run with a Virus C ROM containing the Init single in bank A, program 126.
#include "virusLib/device.h"
#include "virusLib/romloader.h"
#include "libMTSClient.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>

namespace
{
	using namespace synthLib;
	using namespace virusLib;

	class Renderer
	{
	public:
		explicit Renderer(const DeviceCreateParams& params) : device(params, false, settings)
		{
			for (size_t i = 0; i < outputs.size(); ++i)
				outputs[i] = buffers[i].data();
			inputs.fill(silence.data());
		}

		std::vector<float> render(std::vector<SMidiEvent> events = {}, std::vector<float>* auxLeft = nullptr, double seconds = 1.0)
		{
			std::vector<float> audio;
			std::vector<SMidiEvent> responses;
			const auto blocks = static_cast<unsigned>(seconds * device.getSamplerate() / blockSize);
			for (unsigned i = 0; i < blocks; ++i)
			{
				responses.clear();
				device.process(inputs, outputs, blockSize, events, responses);
				events.clear();
				audio.insert(audio.end(), buffers[0].begin(), buffers[0].end());
				if (auxLeft)
					auxLeft->insert(auxLeft->end(), buffers[2].begin(), buffers[2].end());
			}
			return audio;
		}

		void sendDump(SysexBuffer bytes)
		{
			SMidiEvent event(MidiEventSource::Host);
			event.sysex = std::move(bytes);
			render({event});
		}

		std::shared_ptr<MtsClient> settings = std::make_shared<MtsClient>();
		virusLib::Device device;
	private:
		static constexpr size_t blockSize = 64;
		std::array<float, blockSize> silence{};
		std::array<decltype(silence), TAudioOutputs{}.size()> buffers{};
		TAudioInputs inputs{};
		TAudioOutputs outputs{};
	};

	// Find the spectral peak around one fundamental in the final half-second.
	double measure(const std::vector<float>& audio, double rate, double expected)
	{
		const size_t count = audio.size() / 2;
		double bestPower = 0.0, bestFrequency = 0.0;
		constexpr double tau = 6.283185307179586;
		std::vector<double> window(count);
		for (size_t i = 0; i < count; ++i)
			window[i] = audio[audio.size() - count + i] * (1.0 - std::cos(tau * i / count));
		for (int cents = -60; cents <= 60; ++cents)
		{
			const double frequency = expected * std::exp2(cents / 1200.0);
			const double coeff = 2.0 * std::cos(tau * frequency / rate);
			double prev = 0, prev2 = 0;
			for (double sample : window)
			{
				const double current = sample + coeff * prev - prev2;
				prev2 = prev;
				prev = current;
			}
			const double power = prev * prev + prev2 * prev2 - coeff * prev * prev2;
			if (power > bestPower)
			{
				bestPower = power;
				bestFrequency = frequency;
			}
		}
		return bestPower > 1e-10 * count * count ? bestFrequency : 0.0;
	}
}

int main(int argc, char** argv)
{
	using namespace synthLib;
	using namespace virusLib;
	const bool benchmark = argc == 3 && std::string(argv[2]) == "--benchmark";
	if (argc != 2 && !benchmark)
	{
		std::fprintf(stderr, "Usage: virusTuningTest <Virus C ROM> [--benchmark]\n");
		return 2;
	}
	std::ifstream file(argv[1], std::ios::binary);
	DeviceCreateParams params;
	params.romData.assign(std::istreambuf_iterator<char>(file), {});
	if (params.romData.size() != 524288 || ROMLoader::detectModel(params.romData) != DeviceModel::C)
		return 2;
	params.romName = argv[1];
	params.customData = static_cast<uint32_t>(DeviceModel::C);
	params.hostSamplerate = params.preferredSamplerate = 44100;
	ROMFile rom(params.romData, params.romName, DeviceModel::C);
	ROMFile::TPreset single{}, multi{};
	if (!rom.getSingle(0, 126, single) || ROMFile::getSingleName(single).find("Init") == std::string::npos ||
		!rom.getMulti(0, multi))
		return 2;
	std::unique_ptr<MTSClient, decltype(&MTS_DeregisterClient)> client(MTS_RegisterClient(), MTS_DeregisterClient);
	if (!client || MTS_HasMaster(client.get()))
	{
		std::fprintf(stderr, "This local-SysEx test needs a client with no active master.\n");
		return 2;
	}

	Renderer renderer(params);
	renderer.render();
	for (int part = 0; part < 16; ++part)
		multi[MD_PART_STATE + part] = part < 2 ? 1 << MD_PART_ENABLE : 0;
	for (int part = 0; part < 2; ++part)
	{
		multi[MD_PART_MIDI_CHANNEL + part] = static_cast<uint8_t>(part);
		multi[MD_PART_LOW_KEY + part] = 0;
		multi[MD_PART_HIGH_KEY + part] = 127;
		multi[MD_PART_TRANSPOSE + part] = multi[MD_PART_DETUNE + part] = multi[MD_PART_VOLUME + part] = 64;
		multi[MD_PART_OUTPUT_SELECT + part] = 0;
	}
	renderer.sendDump(Microcontroller::createMultiDump(rom, BankNumber::EditBuffer, 0, multi));
	single[17] = single[19] = single[33] = 0; // Sine on oscillator one, with oscillator two muted.
	single[128 + 26] = 66; // Up two semitones.
	single[128 + 27] = 62;
	single[128 + 28] = 0; // Linear bender.
	for (uint8_t part = 0; part < 2; ++part)
		renderer.sendDump(Microcontroller::createSingleDump(rom, BankNumber::EditBuffer, part, single));
	const auto tuning = [](std::initializer_list<uint8_t> changes)
	{
		SMidiEvent event(MidiEventSource::Host);
		event.sysex = {0xf0, 0x7f, 0x7f, 8, 2, 0, static_cast<uint8_t>(changes.size()/4)};
		event.sysex.insert(event.sysex.end(), changes);
		event.sysex.push_back(0xf7);
		return event;
	};
	renderer.render({tuning({69, 69, 0, 0})});
	renderer.sendDump(Microcontroller::createSingleDump(rom, BankNumber::EditBuffer, SINGLE, single));
	const auto before = renderer.render({SMidiEvent(MidiEventSource::Host, 0x90, 69, 100),
		SMidiEvent(MidiEventSource::Host, 0x90, 62, 100)});
	const auto after = renderer.render({tuning({69, 69, 32, 0})});
	const auto finalAudio = renderer.render({tuning({69, 68, 96, 0, 62, 62, 48, 0})});
	const double rate = renderer.device.getSamplerate();
	bool passed = true;
	for (const int key : {69, 62})
	{
		const double hz = 440.0 * std::exp2((key - 69) / 12.0);
		const double first = measure(before, rate, hz);
		const double second = measure(after, rate, hz);
		const double finalHz = measure(finalAudio, rate, hz);
		const double cents = 1200.0 * std::log2(second / first);
		const double finalCents = 1200.0 * std::log2(finalHz / first);
		std::printf("Key %d: %.3f -> %.3f -> %.3f Hz (%+.2f, %+.2f cents from initial pitch)\n",
			key, first, second, finalHz, cents, finalCents);
		passed &= first > 0 && second > 0 && finalHz > 0 && std::abs(cents - (key == 69 ? 25 : 0)) <= 2
			&& std::abs(finalCents - (key == 69 ? -25 : 37.5)) <= 2;
	}
	renderer.sendDump(Microcontroller::createMultiDump(rom, BankNumber::EditBuffer, 0, multi));
	for (uint8_t part = 0; part < 2; ++part)
		renderer.sendDump(Microcontroller::createSingleDump(rom, BankNumber::EditBuffer, part, single));
	renderer.render({SMidiEvent(MidiEventSource::Host, 0x90, 69, 100), SMidiEvent(MidiEventSource::Host, 0x91, 62, 100)});
	// Route only the second part to Out 2 L+R. The first held voice still feeds the main pair.
	renderer.sendDump({0xf0, 0x00, 0x20, 0x33, 0x01, OMNI_DEVICE_ID, PAGE_C, 1, PART_OUTPUT_SELECT, 4, 0xf7});
	std::vector<float> auxLeft;
	const auto mainLeft = renderer.render({}, &auxLeft);
	const auto mainA = measure(mainLeft, rate, 440.0);
	const auto auxD = measure(auxLeft, rate, 293.665);
	const auto mainD = measure(mainLeft, rate, 293.665);
	const auto auxA = measure(auxLeft, rate, 440.0);
	std::printf("Output 1 A/D: %.3f/%.3f Hz; output 2 A/D: %.3f/%.3f Hz\n", mainA, mainD, auxA, auxD);
	passed &= mainA > 0 && auxD > 0 && mainD == 0 && auxA == 0;
	// A later table change must leave held notes untouched in attack-only mode.
	renderer.settings->mode = MtsClient::Mode::NoteOn;
	renderer.render({SMidiEvent(MidiEventSource::Host, 0x80, 69, 0)});
	const auto attack = renderer.render({SMidiEvent(MidiEventSource::Host, 0x90, 69, 100)});
	const auto frozen = renderer.render({tuning({69, 69, 64, 0})});
	const double attackHz = measure(attack, rate, 440.0);
	const double frozenHz = measure(frozen, rate, 440.0);
	std::printf("Attack-only held A: %.3f -> %.3f Hz\n", attackHz, frozenHz);
	passed &= attackHz > 0 && frozenHz > 0 && std::abs(1200 * std::log2(frozenHz / attackHz)) <= 2;

	// Physical assignments and bend ranges must never appear in the logical arrangement.
	std::vector<uint8_t> arrangement, limitedArrangement;
	passed &= renderer.device.getState(arrangement, StateTypeCurrentProgram);
	renderer.settings->partsPerSound = 1;
	renderer.render();
	passed &= renderer.device.getState(limitedArrangement, StateTypeCurrentProgram);
	std::printf("Logical arrangement identical at 16 and 1 parts: %d\n", arrangement == limitedArrangement);
	passed &= !arrangement.empty() && arrangement == limitedArrangement;

	// Fill three tuning parts. The fourth attack must leave the entire chord intact,
	// and a released middle key must be reusable even while its neighbours stay down.
	renderer.settings->mode = MtsClient::Mode::Continuous;
	renderer.settings->partsPerSound = 3;
	renderer.sendDump(Microcontroller::createSingleDump(rom, BankNumber::EditBuffer, SINGLE, single));
	const auto midi = [](uint8_t status, uint8_t key, uint8_t value) { return SMidiEvent(MidiEventSource::Host, status, key, value); };
	const auto chordMatches = [&](const char* name, const std::vector<float>& audio,
		std::initializer_list<int> sounding, std::initializer_list<int> quiet)
	{
		const auto audible = [&](int key) { return measure(audio, rate, 440.0 * std::exp2((key - 69) / 12.0)) > 0; };
		const bool match = std::all_of(sounding.begin(), sounding.end(), audible) && std::none_of(quiet.begin(), quiet.end(), audible);
		std::printf("%s: %s\n", name, match ? "pass" : "FAIL");
		return match;
	};
	renderer.render({midi(0x90, 50, 100), midi(0x90, 57, 100), midi(0x90, 63, 100)});
	passed &= chordMatches("Overflow preserves all three keys", renderer.render({midi(0x90, 67, 100)}), {50, 57, 63}, {67});
	passed &= chordMatches("Middle part reused", renderer.render({midi(0x80, 57, 0), midi(0x90, 71, 100)}), {50, 63, 71}, {57});
	passed &= chordMatches("Pedal protects released key", renderer.render({midi(0xb0, 64, 127), midi(0x90, 63, 0),
		midi(0x90, 67, 100)}), {50, 63, 71}, {67});
	passed &= chordMatches("Pedal lift makes part available", renderer.render({midi(0xb0, 64, 0), midi(0x90, 57, 100)}), {50, 57, 71}, {63});
	// A rejected duplicate still owns its matching note-off. It must not release
	// the subsequent accepted attack of that same key.
	passed &= chordMatches("Dropped duplicate note-off", renderer.render({midi(0x90, 57, 100), midi(0x80, 57, 0),
		midi(0x90, 57, 100), midi(0x80, 57, 0)}), {50, 57, 71}, {});
	renderer.render({midi(0xb0, 120, 0)});

	// Four differently tuned held notes under a repeating fifth key. Include
	// spare parts so a cycling allocator would reach the end several times.
	renderer.settings->partsPerSound = 16;
	renderer.render();
	renderer.render({tuning({60, 60, 32, 0, 62, 61, 96, 0, 64, 64, 48, 0, 67, 66, 112, 0, 72, 72, 16, 0})});
	const auto held = renderer.render({midi(0x90, 60, 90), midi(0x90, 62, 90), midi(0x90, 64, 90), midi(0x90, 67, 90)});
	const std::array<double, 4> expectedKeys{60.25, 61.75, 64.375, 66.875};
	for (int group = 0; group < 4; ++group)
	{
		for (int attack = 0; attack < 11; ++attack)
		{
			renderer.render({midi(0x90, 72, 90)}, nullptr, 0.06);
			renderer.render({midi(0x80, 72, 0)}, nullptr, 0.14);
		}
		const auto chord = renderer.render();
		for (double key : expectedKeys)
		{
			const double expected = 440 * std::exp2((key - 69) / 12.0);
			const double beforeHz = measure(held, rate, expected);
			const double afterHz = measure(chord, rate, expected);
			passed &= beforeHz > 0 && afterHz > 0 && std::abs(1200 * std::log2(afterHz / beforeHz)) <= 3
				&& std::abs(1200 * std::log2(afterHz / expected)) <= 6;
			std::printf("After %d repeated attacks: key %.3f, %.3f -> %.3f Hz\n", (group + 1) * 11, key, beforeHz, afterHz);
		}
	}
	renderer.render({midi(0xb0, 120, 0)});

	renderer.settings->mode = MtsClient::Mode::Off;
	renderer.render();
	renderer.sendDump(Microcontroller::createSingleDump(rom, BankNumber::EditBuffer, SINGLE, single));
	const auto native = renderer.render({SMidiEvent(MidiEventSource::Host, 0x90, 69, 100),
		SMidiEvent(MidiEventSource::Host, 0x90, 62, 100)});
	for (const int key : {69, 62})
	{
		const double hz = 440 * std::exp2((key - 69) / 12.0);
		const auto measured = measure(native, rate, hz);
		std::printf("Native polyphony key %d, %.3f Hz\n", key, measured);
		passed &= measured > 0 && std::abs(1200 * std::log2(measured / hz)) <= 6;
	}
	if (benchmark && passed)
	{
		renderer.settings->mode = MtsClient::Mode::Continuous;
		renderer.sendDump(Microcontroller::createSingleDump(rom, BankNumber::EditBuffer, SINGLE, single));
		for (const uint8_t cap : {16, 4, 1})
		{
			renderer.settings->partsPerSound = cap;
			renderer.render();
			std::vector<SMidiEvent> chord;
			for (uint8_t key = 48; key < 64; ++key)
				chord.emplace_back(MidiEventSource::Host, 0x90, key, 100);
			renderer.render(std::move(chord));
			std::array<double, 5> seconds{};
			for (auto& sample : seconds)
			{
				const auto start = std::chrono::steady_clock::now();
				renderer.render();
				sample = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
			}
			std::sort(seconds.begin(), seconds.end());
			std::printf("Parts per sound %u, median wall time per second of DSP audio %.3f s\n", cap, seconds[2]);
			renderer.render({SMidiEvent(MidiEventSource::Host, 0xb0, 123, 0)});
		}
	}
	return passed ? 0 : 1;
}
