# MTS-ESP for Gearmulator

## Status and scope

The [first hosted plug-in build](https://github.com/Tachy-Bunker/gearmulator-mtsesp/actions/runs/47032587798) packaged the macOS ARM64 artifacts successfully. On Linux, JUCE's VST3 manifest helper loaded graphical 88emu on a host without an ALSA sequencer and aborted inside virtual MIDI port creation. The bridge now checks the Linux backend error immediately after PortMidi initialization. A new hosted run must verify the Linux manifest and archive.

### Builds on updates

The plug-in build workflow replaces the scheduled nightly. A code push to `main` or a manual dispatch builds the Apple Silicon and Linux x86-64 VST3 and CLAP ports, including FX and the model-specific headless CLAPs. Each job uploads its archive for seven days. The broader CMake matrix runs on pull requests or manual dispatch. The first hosted run and native DAW playback checks are pending.

### macOS and Linux source handoff

The [README build guide](../README.md#compiling) includes platform prerequisites, recursive checkout, Release build commands with FX enabled, and a playback check.

At commit `f643b3ff`, the ODDSound client sources are tracked and the CMake project references them within the checkout. Clone with recursive submodules and use CMake 3.22 or later for the bundled JUCE. Enable `gearmulator_BUILD_FX_PLUGIN` to include the mixer effects. Windows x64 was exercised through build and audio tests. GitHub Actions reported no runs for this commit when checked. The local Ubuntu WSL environment lacked a C++ compiler and pkg-config. Native macOS and Linux build and host verification remain open.

The local build trees, test artifacts and release exports were cleaned after the Windows plug-ins were copied elsewhere. References to files under `temp/` and `bin/` below describe the verification runs and their original output locations.

### Windows VST3 re-export and README

Re-exported the twelve installed Windows x64 port bundles (seven instruments and five effects) from the system VST3 folder into `bin/plugins/Release/VST3`. The distributable `bin/plugins/Release/Gearmulator-MTS-ESP-Windows-x64-VST3.zip` contains each bundle’s plug-in binary and module manifest. All 24 archived files matched the installed files by SHA-256. The README now introduces Tachy Bunker’s port for Exomusica and documents tuning, performance settings and per-instrument limits.

### Remaining mixer FX

Installed Osirus, Vavra, Xenia and JE8086 as per-user Windows CLAP and VST3 effects with the suffix `_MTS-ESPFX`. Both formats of all four effects retuned two held MIDI notes independently in local hosts. The running CLAP editors showed “MTS-ESP PORT BY TACHY BUNKER - DONATE AT EXOMUSICA.COM”. A hit test on each caption found the link to https://exomusica.com/resource/1, including on Vavra’s alternate front panel. Local screenshots for design review are in `temp/mts-host/rest-fx-qa`.

External-input tests used a 733 Hz tone in both formats. On Osirus, select Static input with L + R. On Vavra, select Ext L+R as the filter noise source, raise Noise Level and hold a MIDI note. On Xenia, raise MixExternal and hold a MIDI note. All three passed the tone and returned to silence when the source was muted. JE8086 exposes its external inputs with JP-8080 rack firmware. Only MIDI retuning and the editor were verified using the available JP-8000 keyboard firmware.

### OsTIrus mixer FX pilot

Built and installed `OsTIrus_MTS-ESPFX` for Windows CLAP and VST3 in the per-user `Programs/Common` plug-in folders under `dsp56300`. In FL Studio, rescan plug-ins and load the FX version on the source's mixer track. Set **Input Mode** to **Static** and **Input Select** to **L + R** to hear external audio continuously. For MIDI-gated processing, select **Dynamic** and route MIDI to the effect. MTS-ESP controls the pitch of MIDI voices. The incoming audio keeps its own pitch.

The original FX build processed a Static input on every spare tuning part. With a 0.1-peak stereo tone at 733 Hz, the measured output amplitude was 1.580. The allocator now keeps one continuous input path per enabled logical part and reserves spare tuning parts for note-triggered sounds. With the same patch, both installed formats measured 0.104 in Static, zero with input mode Off, and below 0.000001 with the source muted.

Both formats registered as MTS clients in standalone test hosts. Local MIDI Tuning Standard SysEx requested +25 and −37.5 cents on a held A4 and D4. The measured changes were +24 and −37 cents in each format. A separate check switched the loaded patch from Static to Off and back using TI parameter edits. The measured output went to zero and returned to 0.104 in both formats. These tests used a 44.1 kHz host and TI firmware with a Virus C patch.

### Remaining instruments, December 2

Load the instrument whose name ends in `_MTS-ESP` and start an MTS master. Continuous retuning is the default. **MTS-ESP** shows the connection and scale. The synths also accept local MIDI Tuning Standard SysEx when the master is disconnected. The following measurements used a live change of +25 cents on a held A4 and -37.5 cents on a held D4. Each audio host used a 44.1 kHz project.

| Windows CLAP and VST3 | Tested hardware / firmware | Independent notes in Continuous mode | Measured A4 / D4 change |
|---|---|---:|---:|
| Vavra_MTS-ESP | Waldorf microQ 2.23 | 16 | +26 / -36 cents |
| Xenia_MTS-ESP | Waldorf Microwave XT 2.28 | 8 | +26 / -37 cents |
| NodalRed2x_MTS-ESP | Nord Lead 2X | 4 | +24 / -40 cents |
| JE8086_MTS-ESP | Roland JP-8000 keyboard 1.05 | 2 | +25 / -38 cents |
| 88emu_MTS-ESP | SC-55mkII or SC-155mkII 1.01, SCC-1A 1.30, MT-32 old board 1.07 | Native firmware voice allocation | Sound Canvas +25 / -38 cents, MT-32 within 2 cents of the requested shifts |

**Playing the four synths.** The part allocator copies the first sound (the upper patch on JE8086) to spare parts and scans sequentially for a free part on each attack. A held key or sustain pedal reserves its part. A full pool drops the new attack. Repeated notes keep their own note-off order, and oscillator pitch follows the original input channel's tuning table. **Tune at note-on** freezes the tuning for the lifetime of the attack. **Native parts and polyphony** restores the firmware's ordinary allocation and original tuning. At attack the router chooses the closest MIDI key. For an already sounding key the remaining continuous travel is the physical bender range, approximately +/-2 semitones on the Waldorf and JP engines and +/-3 on the Nord. The Nord uses a measured inverse pitch-stick curve. The emulated firmware determines the final pitch resolution.

**Performance.** Vavra and Xenia run at fixed device rates of 44.1 and 40 kHz. Faster and Ultrafast cap the realtime DSP clock at 68% and 50%. Offline rendering restores the full clock. Median process CPU seconds for five seconds of native audio at Full / Faster / Ultrafast were 1.44 / 1.17 / 1.19 on Vavra and 2.06 / 1.84 / 1.48 on Xenia, three runs per setting. The two lower settings were effectively tied on this microQ patch. NodalRed2x, JE8086 and the 88emu boards expose their native clock. The DAW receives audio at its project rate. The fixed-rate engines offer Full for export.

**88emu.** Choose **88emu_MTS-ESP** for the graphical hardware panel, model selection, part editor and stereo mix. The MTS menu can bypass tuning while preserving the original polyphony. The project saves the selected model, tuning setting and tracked part edits. The Windows CLAP editor opened at 1040 x 346. Saving a Sound Canvas sine tone, changing the program, and reloading the saved state restored 440.0 Hz and the original sustained RMS within 0.00002. The model-specific CLAPs are headless. The three Sound Canvas CLAPs also expose four dry stereo groups for MIDI channels 1-4, 5-8, 9-12 and 13-16. The MT-32 has one stereo output and receives its first melodic part on MIDI channel 2 by default.

**Firmware coverage.** The 88emu ROM loader reported four bootable profiles out of 28 after a recursive size and digest scan of the supplied collection and readable ZIP members. SC-55mkII and SC-155mkII share R00233567. SCC-1A R00128567 maps its PCM partials differently. The MT-32 1.07 LA partials use a third mapping. Each hook checks the control firmware before enabling tuning. The available JP-8080 rack file is a 917,504-byte update body. Its boot path requires a complete 1,048,576-byte flash. For local testing, the XT's first EPROM dump needed a leading stray byte removed before interleaving, and the microQ binary needed its byte pairs swapped. Firmware stays in private local folders.

**Verification.** Both plug-in formats rendered independently retuned held notes. Live-master CLAP checks covered per-channel filtering, master release, local SysEx, reconnection during a held chord and different tunings on two octaves of A. The installed model-specific CLAPs passed the same checks with their adjacent ROMs, including isolation of the Sound Canvas dry outputs. The ROM-independent `mtsPartRouter` regression exercises a full pool, overlapping equal keys, sustain, pre-attack expression and note-off ownership. In the supplied `ositest.mid`, four keys are held while the upper key strikes 44 times. Vavra and Xenia reproduced all 44 attacks on the controlled patches. NodalRed2x kept its four sounding notes and JE8086 kept its two. These two smaller pools have no spare part at that point.

Repeated stress renders exposed a brief audio discontinuity in Xenia. It was present in one of five full-score repeats and one of eight repeats with the upper part muted. The muted example happened at 2.72 s, before the first upper attack at 3.10 s. All four held fundamentals recovered at their original frequencies and levels. A control using Native mode, four held notes and no upper attacks also showed intermittent transients. The allocator regression passed, but these results do not establish glitch-free XT audio. The project-local recordings and per-note traces are in `temp/rollout`.

**Windows installation.** The five new graphical CLAP instruments are in `%LOCALAPPDATA%/Programs/Common/CLAP/dsp56300`. Their VST3 bundles are in `%LOCALAPPDATA%/Programs/Common/VST3/dsp56300`. The three new model-specific CLAPs and the ROMs they use are in the `88emu_MTS` subfolder of that CLAP directory. Each graphical port reads its private ROMs from `Documents/The Usual Suspects/<instrument>/roms`. Rescan plug-ins in FL Studio and select the suffixed name. All 13 installed plug-in binaries and five VST3 manifests matched the project exports by SHA-256. The ten graphical binaries passed the installed live-master CLAP and local SysEx VST3 runs with their normal ROM search paths. The allocator, dynamic samplerate and resampler latency CTest cases passed in Release.

### Performance menu and render-mode switching

Open **Performance** immediately to the right of **MTS-ESP**. Choose one entry under **Realtime Quality** and one under **Export Quality**. Both settings belong to the instance and are saved with the DAW project. A fresh instance starts at Full for both. Opening an older project retains its manual Device Samplerate until a Performance choice is made. Selecting a rate in the advanced Device Samplerate settings returns that instance to manual control.

| Choice | Osirus | OsTIrus |
|---|---|---|
| Realtime Full | Native 46,875 Hz | Project rate, or closest supported rate |
| Realtime Faster | 46,875 Hz, DSP clock capped at 68% | 32,000 Hz |
| Realtime Ultrafast | 46,875 Hz, DSP clock capped at 50% | 32,000 Hz, DSP clock capped at 50% |
| Export Full | Native 46,875 Hz | Project rate, or closest supported rate |
| Export 2x and 4x | Unavailable on the fixed-rate engine | Available when the exact multiple is a supported engine rate |

The TI family supports 32, 44.1, 48, 64, 88.2 and 96 kHz. A 48 kHz project offers a true 96 kHz 2x render. A 22.05 kHz project can render at 88.2 kHz using 4x. At 44.1 or 48 kHz, 4x exceeds the hardware range. If a saved multiplier becomes unavailable after a project-rate change, the instance uses Full for that bounce and retains the selection for compatible rates. The host still receives audio at its project rate. Export releases the realtime DSP clock cap. Lower clocks leave fewer cycles for demanding patches. The cheaper resampling algorithm alone gave mixed benchmark timings.

The TI firmware sets oscillator increments at note-on. An immediate switch from 32 to 88.2 kHz turned a held A into a 1,212 Hz note. Moving and centering the wheel left that error in place. A fresh attack at the new rate measured 440 Hz. The plug-in queues a rate change through held and sustained notes, waits for 50 ms below -100 dBFS across the device outputs after release, and then switches. A fresh instance can change immediately. The same rule protects the return from an offline bounce. The mode switch follows the CLAP or VST3 host's offline notification.

The Windows CLAP and VST3 audio hosts each held an A through the export notification, released it, played an export note, and repeated the test on return to realtime. At a 44.1 kHz project rate the TI reported 32,000 Hz during the held realtime note, 88,200 Hz after release in export, and 32,000 Hz again after release in realtime. Recorded pitches ranged from 439.49 to 440.39 Hz. The tests also exercised 96 kHz at 2x, 88.2 kHz at 4x from a 22.05 kHz project, and the fallback for a recalled 4x setting at 48 kHz. Osirus retained its native 46,875 Hz through the clock changes. The sustained-key, repeated-key, secondary-output release-tail, dynamic samplerate and resampler latency regressions passed.

The final CLAP recalls both Performance choices and an older manual 32 kHz/75% clock state. Loading a new Full-clock project after that manual state restored 100% in export. TI native-polyphony mode also held pitch during the transition. In both running editors, clicking Performance offered two independently checked groups. The Osirus controls matched the oscillator selector's measured width and height. Both credit elements retained the Exomusica URL. Editor and menu screenshots are in the project-local `temp/mts-host/quality-qa` folder.

Installed both Windows x64 instruments as VST3 and CLAP, including the additional top-level Osirus CLAP that FL Studio loads. Five installed binaries and both manifests matched the Release exports by SHA-256. All four official VST3 hashes matched their original inventory. Previous port copies are backed up in `temp/mts-host/pre-quality-menu`. All five installed binaries retuned two held keys independently via local MTS SysEx. The exact timing of `ositest.mid` produced all 44 upper attacks in both formats on both synths. No held pitch moved more than 1.3 cents from its starting value. The CLAP score checks used Ultrafast.

The installed CLAP benchmark replayed the 13.415-second polyphonic lead score at a 44.1 kHz project rate and 256-frame buffers in continuous tuning mode with a 16-part limit. Each entry below is a median of five fresh-instance runs with all six combinations shuffled in each round. CPU seconds sum work across threads. The callback figure is the median of the runs' 99th-percentile audio callback times. Boot, patch loading and file writing are outside the timed interval.

| Instrument | Metric | Full | Faster | Ultrafast |
|---|---|---:|---:|---:|
| Osirus | Process CPU seconds | 3.50 | 3.13 | 3.38 |
| Osirus | Callback p99, ms | 2.47 | 1.83 | 2.85 |
| OsTIrus | Process CPU seconds | 10.66 | 7.14 | 6.88 |
| OsTIrus | Callback p99, ms | 4.64 | 2.93 | 6.87 |

Faster reduced both median CPU time and callback duration in the unrestricted runs. The follow-up pinned the test host to the same four logical processors (affinity mask 0x55). Each instrument ran all six possible orderings of the three settings, with a fresh instance per render.

| Instrument | Metric, six-run median | Full | Faster | Ultrafast |
|---|---|---:|---:|---:|
| Osirus | Process CPU seconds | 3.02 | 2.94 | 2.45 |
| Osirus | Callback p99, ms | 1.79 | 2.29 | 1.46 |
| OsTIrus | Process CPU seconds | 7.79 | 6.40 | 5.35 |
| OsTIrus | Callback p99, ms | 3.26 | 2.39 | 2.92 |

Ultrafast saved about 19% of process CPU on Osirus and 31% on OsTIrus against Full in the fixed-affinity comparison. Its slowest callbacks varied between runs. Faster was the more consistent realtime choice for OsTIrus. Lower clock limits can reduce the voice count a demanding sound can sustain. Both instruments default to Full. Local reproduction tools are `suite-quality.py`, `check-installed-quality.py`, `bench-quality-final.py` and `bench-quality-balanced.py` in `temp/mts-host`. The maintained guard regression is in `dynamicSamplerate_test`.

### Virus performance on the FL Studio score

The user confirmed the first-free allocator in FL Studio. The MAME resampler now checks the channel's full retained input history before filtering. A silent channel produces a cleared output block while the sample clock advances normally. A release tail, impulse or quiet signal in the history still runs through the original filter. This also applies to the stereo input of an instrument that only receives MIDI. Osirus resamples from its fixed 46,875 Hz device rate. OsTIrus bypasses the resampler when the engine and host rates match.

The Windows CLAP benchmark used the Virus C ROM and TI firmware, the same polyphonic `smoovLd zs` patch, continuous tuning, 16 parts, 100% DSP clock, HQ resampling, a 44.1 kHz host and 256-frame buffers. It applied local MTS offsets and replayed the exact MIDI timing from the user's score. Each figure is the median of five fresh-instance renders in shuffled order. Process CPU counts work across all threads over 13.415 seconds of audio. The callback column is the median of the five per-run 99th percentiles. Boot, patch loading and file writes were outside the timed interval.

| Instrument and device rate | CPU seconds, prior → revised | 99th-percentile callback, prior → revised |
|---|---:|---:|
| Osirus, 46,875 Hz | 5.31 → 3.33 | 3.19 → 2.08 ms |
| OsTIrus, 32,000 Hz | 10.94 → 6.97 | 5.01 → 3.29 ms |
| OsTIrus, 44,100 Hz | 9.36 → 9.72 | 3.90 → 4.00 ms |

Osirus produced the same main-output samples in all ten poly-lead recordings. At matched rates the TI control gave mixed results. Four further alternating runs per build on one logical processor from each physical core gave median CPU times of 9.06 and 8.66 seconds. There was no repeatable improvement at the native rate. A separate prototype reduced the work of scanning TI synchronization markers and creating silent DSP input frames. Its native-device render times overlapped the control in reverse-order runs, so it stays out of the release.

For OsTIrus, **Device Samplerate → Automatic (Match with host)** keeps the normal bandwidth. **32000 Hz** is an optional per-instance choice under **Undocumented, use with care**. It limits the engine bandwidth to 16 kHz and can change the sound of a bright patch. On this score, using eight parts instead of 16 at the default rates changed median CPU by about 1% on Osirus and 3% on OsTIrus in a separate three-run comparison, within the run-to-run spread. Lowering the clock to 75% also gave mixed results. All 44 upper notes played on both instruments in the sine control at eight parts and at the lower clock. Keep the 16-part, 100% clock defaults.

The benchmark host, logs, private ROM settings and waveforms stay local in `temp/mts-host`. To repeat the five-run package comparison in this workspace, run `python temp/mts-host/perf-compare.py embench 5` with the MTS master closed. The maintained regression in `resamplerLatency_test` compares pulses on separate channels, a very quiet pulse and silence across block boundaries against the full HQ and lo-fi filters. Both reference checks and all 36 input and MIDI latency cases passed.

Both Windows x64 instruments are installed as CLAP and VST3, including FL Studio's separate top-level Osirus CLAP. All five installed binaries and both VST3 manifests match the Release exports by SHA-256. The prior copies are in `temp/mts-host/pre-performance`. The CLAP and VST3 score tests detected 44 of 44 upper attacks with at most 1.2 cents of variation from the four held pitches' starting values. All five installed binaries followed independent local SysEx retunes during a chord. Both Release CLAPs also filtered an unmapped key, followed a live master, switched to local tuning on disconnect, and followed a reattached master while the key was still held. The temporary master was removed. The Virus C allocator, sustain, output-isolation and native-polyphony regressions passed.

The measured change is ready for use. The remaining native-rate TI performance question is where its two DSP threads spend time on demanding patches in FL Studio. Profile that workload before changing synchronization or firmware behavior. The other emulators remain a separate tuning milestone.

### FL Studio held-chord score regression

On every note-on the Virus allocator now searches the sound's prepared parts from the lowest physical MIDI channel upward. It stops at the first part with both its key and sustain released. An occupied part keeps its channel and its tuning. Continuous mode still follows changes from the MTS master. The previous oldest-release policy spread a repeated melody note across every spare part. Full-pool behavior and the user's logical multi are preserved.

The supplied `ositest.mid` holds MIDI keys 60, 62, 64 and 67 beneath 44 short attacks on key 72 at 140 BPM on channel 1. Its peak is five keys down. It sends no pitch-wheel, pedal or program events. A Virus C regression using this chord shape traced all 44 upper note-ons to physical channel 5. The four measured lower pitches stayed within one cent of their pre-attack values at all four checkpoints. The regression lives in `source/axel/virusTuningTest.cpp`. The original MIDI stays local.

Both installed Virus instruments replayed the exact MIDI timing in CLAP and VST3 with the Virus C factory lead `smoovLd zs` in its saved Poly key mode. The test applied local MTS offsets of +25, −25, +37.5, −12.5 and +12.5 cents to the five keys. It compared each lead render with a chord-only control. A separate sine render verified all 44 attacks and measured at most 1.2 cents of variation from each held note's starting pitch during the pulse train. The intermittent large pitch jump reported in FL Studio was not reproduced in the pre-change poly-lead host renders. A listening reference from the updated OsTIrus CLAP is in `temp/mts-host/ositest-OsTIrus-poly-lead.wav`.

The four installed Release instruments match the workspace exports. FL Studio also loaded a separate, administrator-owned `Common Files/CLAP/Osirus_MTS-ESP.clap`. That copy was updated, hash-checked and exercised independently. Previous files are backed up in `temp/mts-host/pre-score-fix`.

### Virus part allocation and OsTIrus footer revision

Revision 85f6f742 introduced protection for key-held and sustain-held parts. That revision preferred an unused copy, then the earliest released copy of the same sound. The score regression above replaces that search order. When all copies of that sound are occupied, an extra note-on is ignored. The Virus C audio regression filled a three-part pool and measured the original chord after a fourth attack. It also checked reuse of a released middle key, sustain down/up, and a rejected repeated note followed by another attack of the same pitch. All five checks passed, alongside the existing tuning, output isolation and native-mode tests.

The OsTIrus MTS-ESP control sits directly below SINGLE and MULTI. In the installed CLAP editor at 100% scale, a hit test found both the tuning control and the lower-right credit, and clicking the tuning control opened the mode and part-limit menu. The credit reads “EXOMUSICA.COM | DSP56K EMU | MTS-ESP PORT BY TACHY BUNKER” and links to https://exomusica.com/resource/1. Project-local screenshots of the editor and menu are under `temp/mts-host/footer-qa`.

All four revised Windows x64 Virus instruments were installed and matched their Release binaries by SHA-256. In separate CLAP and VST3 hosts, both instruments followed local SysEx changes of +25 and −37.5 cents on held keys. The measured shifts were +24 or +25 and −37 cents. The previous builds are in `temp/mts-host/pre-polyphony`. The four official Virus VST3 hashes still match the original inventory.

### Installed Windows x64 instruments, 2026-12-02

| Port | Installed formats | Host outputs | Tuning |
|---|---|---|---|
| Osirus_MTS-ESP | VST3 and CLAP | Three stereo pairs | Independent copied parts, Virus B 4v9 and Virus C 6v6 verified |
| OsTIrus_MTS-ESP | VST3 and CLAP | Six stereo pairs | Independent copied parts, TI-family firmware verified |
| 88emu_SC55mkII_MTS-ESP | CLAP | Hardware mix and four dry stereo groups | Native per-voice tuning, SC-55mkII control ROM 1.01 |

The Virus instruments are installed under the system Common Files VST3 and CLAP directories in `dsp56300`. The Sound Canvas port is installed under `%LOCALAPPDATA%/Programs/Common/CLAP/dsp56300/88emu_SC55mkII`. Local Release exports are under `bin/plugins/Release`. The old port copies were backed up under `temp/mts-host/preinstall`; all four pre-existing official Virus instrument/FX VST3 binaries retained their original SHA-256 hashes. The public fork receives source and documentation. No firmware or installed plug-ins are tracked.

Real VST3 and CLAP hosts rendered audio from the installed binaries. All five accepted live changes to an already-held chord. All three CLAPs also filtered unmapped notes, followed local MIDI Tuning Standard SysEx after master removal, followed a reattached master, and retuned separate octaves of A independently. CLAP IDs are `com.theusualsuspects.XmOs`, `com.theusualsuspects.XmTi` and `com.exomusica.88emu.sc55mkii.mtsesp`. The Virus VST3 factories reported distinct instrument IDs alongside the official factories. The test master was deregistered.

Next work covers firmware-level tuned native polyphony on Virus, additional 88emu control ROMs, and pitch experiments for the other suite engines. Only the instrument editions listed above have been installed and audio-tested. Host-project recall of mode/limit and release-tail behavior on complex patches remain useful DAW regression cases.

The user wants side-by-side ports named Osirus_MTS-ESP and OsTIrus_MTS-ESP, with separate plug-in identifiers. Install the ports alongside the original instruments. Both Virus instruments are multitimbral. The Osirus donation caption is “MTS-ESP PORT BY TACHY BUNKER - DONATE AT EXOMUSICA.COM” and opens https://exomusica.com/resource/1.

The Virus production device now prepares copied parts, assigns simultaneous notes, polls held-note tuning, and parses local MTS SysEx. The logical patch/multi edit buffers remain the source for saved state. A Release Virus C regression using two notes on the same input channel measured +24/0 cents and then -26/+37 cents for requested +25/0 and -25/+37.5 changes. In note-on-only mode a sustained A stayed at 432.941 Hz across a table change. The two-part output test isolated A on output 1 and D on output 2. A preliminary packaged Osirus CLAP registered one client, filtered an unmapped key and retuned a held chord from a live multichannel master. The baseline VST3 registered zero clients and measured zero pitch change under the same master. Both installed Virus VST3s passed this live-master check, including the default Virus B ROM in the Osirus installation. Both installed Virus CLAPs also passed using their normal per-port firmware folders.

The tuning modes use a linear physical pitch bender for each allocated part. At attack the allocator picks the nearest MIDI key and applies the remaining fractional offset. A held note can subsequently move up to 48 semitones in either direction from that output key, including performance bend. A patch with pitch-bend modulation destinations may respond to tuning bends. Reusing a released part can bend a long envelope tail. The allocator has key and sustain state, but no per-part envelope-silence reading from these ROMs. Full tuned native polyphony still needs a firmware-level per-voice pitch control.

The user supplied a Roland ROM collection and authorized brief live-master tests with their existing FL Studio client open. The OsTIrus CLAP registered one additional client and advertised six stereo outputs. With the local TI firmware, unmapped A4 was silent. A4 and D4 moved +24 and -37 cents under a live master. Held A4 returned to 439.746 Hz on master disconnect, moved to 445.885 Hz on local SysEx, then followed the reconnected master to 432.191 Hz. The Virus C logical arrangement serialized identically with a 16-part and a one-part limit. An additional bypass test found that firmware retains the previous physical bender on returning to native polyphony. The corrected transition is covered by the native-polyphony regression below.

The native-polyphony regression now passes. After disabling tuning with a one-part limit and a non-12-TET local table, native Virus C played A and D together at 440.000 and 294.004 Hz. The allocator now restores the performer's pitch bend and sustain when returning to the firmware. With the Virus C Init patch, 44.1 kHz, 64-frame blocks and 16 note-ons, median wall time over five one-second offline renders on this machine was 0.222 s at 16 parts, 0.209 s at four, and 0.165 s at one. This measures a single patch and machine. This measurement used the earlier voice-stealing allocator. With the revised allocator, a lower cap can suppress new attacks.

For 88emu, use the SC-55mkII, firmware 1.01, in the supplied collection's `Roland SC-55 mkI/sc55mk2` subfolder. All four required images match registered MD5 values for the internal MCU, control program and both wave chips. The folder name says mkI but the control image is the mkII R00233567. Keep the ROMs external. A board probe booted the original firmware, played 18 notes across eight channels and traced physical GP voice slots. On this revision SRAM 0x4e78 holds each slot's part, 0x5118 its original MIDI key and 0x4c + 0x70 * part the receive channel. A second experiment changed the receive channels of all 16 parts, including the rhythm part. The board pitch hook checks the control ROM digest before using these addresses. The separate headless CLAP applies the per-key correction directly to each active PCM voice. Four additional dry stereo outputs group MIDI channels 1–4, 5–8, 9–12 and 13–16 alongside the normal hardware mix. The installed CLAP booted using firmware beside its binary. With its factory Sine Wave (bank 8, program 80, zero-based), two held notes moved +25 and -38 cents. Two A notes an octave apart moved +40 and -30 cents on the same input channel. Unmapped filtering, local SysEx, master disconnect/reconnect and dry output isolation passed. The optional 88lib C interface suite passed 436 checks with the supplied ROM directory.

## Using the Sound Canvas port

Select **88emu_SC55mkII_MTS-ESP** in a CLAP host. This is a headless instrument. It registers a tuning client automatically and uses the original firmware's voice allocation and MIDI pitch bend. It can read the four SC-55mkII images beside its binary or from an `EMU88_ROM_PATH` folder. This Windows installation uses the standard per-user CLAP directory and four local ROM copies. The repository and build exports contain no ROMs.

The main output is the complete hardware mix. To mix the instruments separately, enable the four **Dry MIDI** outputs and use those tracks. MIDI channels 1–4 feed the first, 5–8 the second, 9–12 the third, and 13–16 the fourth. The dry outputs precede the shared hardware effects and output circuit. Routing both the main mix and the dry tracks to speakers duplicates the dry signal. To stop an unused GS part from accepting notes, set its Rx Channel to Off or turn off Rx Note Message. This board's inactive voice slots already skip most of the GP synthesis work.

The pitch correction multiplies the firmware's PCM playback increment, bounded by the chip's 16-bit phase increment. Drum sounds and multisample patches retain their original key mappings. The SC-55mkII 1.01 is the only supported 88emu control ROM in this port.

## Using the Virus ports

1. Select **Osirus_MTS-ESP** or **OsTIrus_MTS-ESP** in the host, use the local emulation device and load the synth's firmware as usual. The DSPBridge server has no tuning transport yet.
2. Load an MTS-ESP master in the same session and route MIDI notes to the instrument. The port registers its own client. Click **MTS-ESP** in the instrument footer to see the connection status and scale name.
3. **Continuous retuning** is the default. **Tune at note-on** holds the tuning chosen at attack. **Off (native polyphony)** gives the original firmware its normal parts and note allocation. Off disables tuning.
4. **Maximum parts per sound** limits the number of physical parts used for one logical sound. A single patch can use up to 16 parts, or four with Snow firmware. In a multi, each enabled sound keeps its part and the remaining parts are distributed among those sounds. When all copies of a sound are key-held or sustain-held, a new attack is skipped. To give one sound more independent pitches in Multi mode, disable unused timbres. The mode and limit are saved in the host project.
5. MTS SysEx received in the absence of a master supplies the local table. Normal device-specific patch SysEx continues to the emulator. Part Output Select routes each sound and its copies to the selected hardware output pair. Enable that output in the host.

The target is a Windows x64 VST3 and CLAP update for the existing instruments, with independent tuning of simultaneous notes and real-time changes to sounding notes. The origin of this checkout is Tachy-Bunker/gearmulator-mtsesp, branch main. Update this document each working turn with tested revisions, commands, results, blockers and the next experiment.

## Implementation and acceptance

The user selected both modes. Default to copying the source patch into spare multitimbral parts when tuning is active. Offer native polyphony as a separate choice. In the default mode reserve only available parts, route the original input channel into the SDK lookup, give concurrent notes independent pitch controls, mirror edits and expression, retain sustained notes, and restore the user's multi on exit. Test single mode, pre-existing multis, MIDI channels shared by layered parts, all parts occupied and project reload. Native mode needs a verified pitch hook for each engine/ROM.

1. Establish a Windows build with the pinned recursive submodules and Visual Studio 2022 Build Tools. Keep the build tree, staged plug-ins, measurements and installation backups under the project. Give each port a distinct plug-in ID and preserve the official installation and user data. Keep ROMs and build products out of the commit.
2. Locate a pitch control for each engine and prove it with rendered audio before advertising client support. Start with Osirus using two simultaneous notes on one MIDI channel. Change only one held note by 37 cents, then retune the two in opposite directions, without reattacking either. Repeat for two octaves of the same pitch class. Verify existing pitch bend, sustain, release tails, voice stealing, unison, arpeggiation and part routing. Record supported ROM/model combinations.
3. Use ODDSound's Client sources and license from the supplied local checkout. Register a client per instance. Apply channel-specific tables and unmapped-key filtering, support continuous and note-on-only modes and a per-instance off setting. Parse MTS SysEx with local fallback, preserve unrelated device SysEx, expose master, scale and library status, and check master attach/detach. Cover the independent 88emu entry points. Frequency-to-note helpers are relevant where an engine converts frequencies back to outgoing MIDI.
4. Repeat the pitch experiment across OsTIrus, Vavra, Xenia, Nodal Red 2x, JE-8086 and the individual 88emu engines. Test VST3 and CLAP in a host with multiple instances and verify project reload, MIDI timing and unchanged default tuning. Document any engine or edition still awaiting verification.
5. Verify existing multi-output instruments with distinct parts routed to separate host buses. Trace 88emu's board outputs before adding ports. Evaluate firmware voice limits and part receive switches per model. Compare callback time and underruns for the same MIDI and ROM at the same sample rate and block size, including idle and saturated cases.
6. Stage and scan Release builds. Inventory actual installed paths and IDs, back up any previous port binaries, install the port variants side by side and verify loading with the existing ROMs and presets. Commit source and documentation, push to the fork and compare the remote and local revisions.

## Initial checkout findings

- The nine top-level submodules were uninitialized. CMake and Visual Studio Build Tools are present. Git is bundled under Visual Studio 2019. A process-scoped safe.directory override allows read access in the sandbox.
- The shared JUCE processor routes MIDI into emulated devices. Virus firmware controls voice allocation and synthesis. The existing Virus DSP memory patch list is empty. A MIDI channel bend would also move other notes sounding on that channel.
- Osirus declares three stereo output buses and OsTIrus six in instrument builds. Vavra, Xenia and Nodal Red 2x also declare auxiliary outputs. Host activation, firmware routing and format-specific behavior still require testing.
- The 88emu headless CLAP has a separate processor and a single stereo output. Its GS parameter model exposes twelve scale-tuning offsets per part, insufficient for independent tuning of arbitrary keys in different octaves. Inspect voice ownership in each chip/board model and its audio sends.
- The system VST3 dsp56300 folder contains live binaries alongside versioned copies, ROMs, banks and skins. Identify exact installed variants before replacing anything.

## Windows feasibility run

- Initialized the pinned recursive submodules successfully. Configured Visual Studio 2022 x64 with CMake 4.1.1 in `temp/mts-win64`. Selected VST3, CLAP and FX variants, disabled VST2 and the installer. Standalone ASIO is unnecessary for this build. Baseline Osirus Release builds log to `temp/mts-win64/osirus-build.log`.
- Compiled ODDSound's unmodified client with MSVC 19.44. The standalone probe in `temp/mts-client-probe` registered a client with no master, applied an MTS single-note real-time SysEx message to key 69, and read 446.4003408 Hz (+25 cents), while key 70 stayed at 466.1637615 Hz. The system has libMTS installed. This test exercises the client table only.
- An independent live master/client SDK round trip passed on this Windows x64 machine. A4 read 440 Hz on channel 1 and 445 Hz on channel 2, the unmapped key was filtered on channel 2 only, and the client observed the scale name and master disconnection. The probe skipped registration if the runtime was already in use. The SDK calls GetModuleHandle at startup. In a console without shell32/ole32 imports it silently fell back to local tables. The vendored CMake target retains both required imports for 64-bit MSVC consumers.
- Virus edit buffers expose Part Enable, Part Output Select, part MIDI channel, per-part detune and single-preset copies. The firmware acknowledges preset writes asynchronously. A clone must be ready before it can sound a note. Verify pitch resolution, pitch-bend ranges and changes to already-sounding notes on hardware-emulated audio.
- 88emuPlayer is a standalone target. The separate headless CLAP is the existing plug-in. CM-64 exposes its LA and PCM halves separately inside the engine before analog mixing, a potential two-stem output for that model. Other models require their own output analysis.

## Virus C feasibility experiment

Base commit `2c4c242016ebe66e86ea9afe1bf3b5f1a811f7e0`. The client and license are vendored from ODDSound revision `f214739b8832e7f297cb9970d0c0efbf783f1462`. Build the optional `virusTuningTest` target with testing enabled, then run it with the path to the Virus C 6v6 ROM (SHA-256 `c2b75cd0cee8f42ebafc6f491227fb4d61edfa526760ac9f9a4f4d25dffcc199`) and no active MTS master. The ROM stays external.

The test prepares a two-part multi and copies the same single to both edit buffers before the chord. Both tuning lookups use input channel 1. The emulator receives independent bends on channels 1 and 2. The test measures fundamentals in rendered DSP audio after the notes have started.

The first render with the original Init oscillator mix and exponential bender measured +13 cents for a +25-cent request. With an isolated sine and a linear two-semitone bender the measured change was +25 cents on A4 and 0 cents on D4. This verifies the physical mechanism on the supplied Virus C ROM. A production allocator must account for the original patch's bend curve, range, expression and modulation routings. The proof prepares copies in advance and does not implement dynamic allocation.

The Release CMake target passed a second held-chord test. A4 measured 440.254, 446.658 and 433.692 Hz, for changes of +25 and -26 cents. D4 measured 294.174, 294.174 and 300.702 Hz, for changes of 0 and +38 cents. The second message requested -25 and +37.5 cents. The spectral search uses a one-cent grid and a two-cent acceptance tolerance. No new note-on events occurred between measurements.

Changing the second part's Part Output Select to Out 2 L+R during the held chord also passed. The main left channel carried 433.692 Hz and the auxiliary left channel carried 300.703 Hz. Neither channel had a detectable fundamental from the other part at the test threshold. The Galaxpel Osirus skin already implements part mute and solo through Part Enable. CPU savings still need profiling.

At this feasibility checkpoint, the SDK was linked into the ROM test and the plug-in targets were baseline builds. The next step was to connect the default allocator to the Virus edit-buffer and MIDI paths. Preserve the logical source multi across host state saves. Queue preset copies before use and handle firmware acknowledgement, pedal-held voices, mirrored edits and exhaustion explicitly. Then use the same audio assertions through both plug-in formats, under a live master and with local SysEx. Native-mode firmware pitch research and the other instrument backends remain open.

For native-mode research, the Virus TI manual describes Pure Tuning as an adjustment to the pitch of each note in a chord. Compare traces for a held chord with this control at Tempered and Pure to locate a candidate per-voice correction. Verify key and part identity across voice stealing and unison before using such a hook. This is an experiment for the TI family. [Access Virus TI manual, Pure Tuning](https://c3.zzounds.com/media/AccessVirusTIManual-bcb23552ec691aedabb6e06f54640f7f.pdf#page=161)

## Baseline handoff on 2026-12-02 (before plug-in integration)

The user opened the staged Osirus. This baseline plug-in has no MTS-ESP client registration or tuning control. Host routing cannot enable reception in this binary. The first user-facing acceptance test is to load a master and the integrated Osirus in the same project, hold a chord, and change one key's tuning from the master while listening to both notes.

The Release Osirus VST3 and CLAP baseline builds both succeeded. A factory-load smoke test passed for `bin/plugins/Release/VST3/Osirus.vst3` and `bin/plugins/Release/CLAP/Osirus.clap`. The latter reports ID `com.theusualsuspects.TusV`. These binaries contain the fork's original instrument behavior.

The audio test passed before the final Windows import change. After relinking, the executable detected an active system master and declined the local SysEx test as designed. A separate read-only query confirmed the master's scale was “New scale” and A4 was 440 Hz. Repeat the final linked local-SysEx test when the master is offline. This was the baseline handoff. Current integration, deployment and remaining work are recorded at the top of this document.
