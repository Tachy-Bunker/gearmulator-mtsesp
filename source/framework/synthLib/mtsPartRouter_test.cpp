#include "mtsPartRouter.h"

#include <cstdio>

namespace
{
	double tuning[128]{};
}

// Keep the allocator regression independent of a musician's system-wide master.
MTSClient* MTS_RegisterClient() { return nullptr; }
void MTS_DeregisterClient(MTSClient*) {}
bool MTS_ShouldFilterNote(MTSClient*, char key, signed char) { return key == 99; }
double MTS_RetuningInSemitones(MTSClient*, char key, signed char) { return tuning[static_cast<unsigned char>(key)]; }

int main()
{
	using namespace synthLib;
	MtsPartRouter router(3, 2, nullptr);
	std::vector<SMidiEvent> out;
	auto emit = [&](const SMidiEvent& e) { out.push_back(e); };
	auto send = [&](int status, int a, int b)
	{
		out.clear();
		router.route(SMidiEvent(MidiEventSource::Host, status, a, b, 27), emit);
	};
	auto last = [&](int status, int key)
	{
		return !out.empty() && out.back().a == status && out.back().b == key && out.back().offset == 27;
	};
	auto check = [](bool ok, const char* message)
	{
		if (!ok) std::fprintf(stderr, "%s\n", message);
		return ok;
	};
	bool ok = true;
	send(0xb4, 1, 96);
	send(0x94, 60, 100);
	ok &= check(last(0x90, 60) && out.front().a == 0xb0 && out.front().c == 96, "pre-attack modulation");
	send(0x94, 99, 100);
	ok &= check(out.empty(), "filtered key consumed a part");
	send(0x94, 60, 100);
	ok &= check(last(0x91, 60), "overlapping equal keys");
	send(0x93, 65, 100);
	ok &= check(last(0x92, 65), "third part");
	send(0x94, 60, 100);
	ok &= check(out.empty(), "full pool stole a held note");
	send(0xb4, 64, 127);
	send(0x84, 60, 0);
	send(0x93, 68, 100);
	ok &= check(out.empty(), "sustained part was reused");
	tuning[65] = -.375;
	router.refresh(SMidiEvent(MidiEventSource::Host), emit);
	ok &= check(out.size() == 1 && out.front().a == 0xe2 && out.front().c == 52, "independent held retuning");
	send(0xb4, 64, 0);
	ok &= check(last(0x80, 60), "sustain released the wrong copy");
	send(0x93, 69, 100);
	ok &= check(last(0x90, 69), "new note did not seek free part");
	send(0x84, 60, 0);
	ok &= check(last(0x81, 60), "FIFO note-off order");
	send(0x84, 60, 0);
	ok &= check(out.empty(), "dropped note-off released another key");
	return ok ? 0 : 1;
}
