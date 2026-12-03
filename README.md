# Gearmulator MTS-ESP microtuning port

**Tachy Bunker made this MTS-ESP microtuning port of Gearmulator to support the [Exomusica project](https://exomusica.com/resource/1).** The microtonal port includes seven instruments and five mixer effects in VST3 and CLAP. Look for `_MTS-ESP` on instruments and `_MTS-ESPFX` on effects. Their distinct plug-in IDs let them coexist with upstream Gearmulator. Supply the firmware for the model you want to play.
Support the Exomusical cause to make accessible experimental music, by signing up on our [Website](https://exomusica.com) or joining the [Discord](https://discord.gg/nMCPA25rFe) !

**[Download macOS and Linux builds](https://github.com/Tachy-Bunker/gearmulator-mtsesp/actions/workflows/plugin-builds.yml)** · [Build from source](#compiling)

Select a successful run and download your platform under **Artifacts** (GitHub sign-in required). Unzip the download, then extract the `.tar.gz` inside. It contains the VST3 and CLAP plug-ins for Apple Silicon or Linux x86-64. Artifacts expire after seven days. Code updates to `main` trigger a build, and maintainers can also choose **Run workflow**.

### Playing in a tuning

Load an MTS-ESP master in your DAW, choose a scale, and route MIDI to the port. The graphical instrument’s **MTS-ESP** control shows the master connection and scale. In **Continuous** mode, changing the tuning also moves notes you are holding. The client follows the tuning for the incoming MIDI channel and skips keys the master marks as unmapped. With the master disconnected, the port can receive local MIDI Tuning Standard SysEx. In the mixer effects, tuning acts on MIDI voices. Incoming audio keeps its pitch.

The Virus, Waldorf, Nord and JP ports obtain independent pitches by placing copies of a sound on spare multitimbral parts. Each attack takes the first free part. Held and sustained notes keep theirs, and a full pool skips the new attack. Once a key and its pedal are released, reusing that part can bend a lingering release tail. **Tune at note-on** keeps each attack at its initial tuning. **Native** mode restores the firmware’s normal polyphony and turns microtuning off. The graphical 88emu uses a separate, firmware-specific voice pitch control.

| Instrument | Independent tuning and limits |
|---|---|
| **Osirus** · Virus A/B/C | Up to 16 parts. In a multi, each enabled timbre keeps its part and the others are shared. Disable unused timbres to give one sound more independent pitches. Held-note travel and performance bend share a ±48-semitone range from the assigned MIDI key. Patches that use the bend wheel as a modulation source can change timbre as they retune. Use the local device for MTS-ESP. |
| **OsTIrus** · Virus TI/TI2/Snow | Same allocation and bend limits as Osirus. TI/TI2 provide up to 16 parts and Snow provides four. Both Virus FX versions keep one continuous external-input path per enabled timbre so spare tuning parts do not multiply its level. |
| **Vavra** · microQ | Up to 16 independently tuned notes on copies of the first sound. The nearest MIDI key is chosen at attack. Subsequent travel is about ±2 semitones from that key. |
| **Xenia** · Microwave XT | Up to eight independently tuned notes, with about ±2 semitones of travel after attack. Stress tests occasionally produced a brief transient, including in Native mode. |
| **NodalRed2x** · Nord Lead 2X | Up to four independently tuned notes. A calibrated pitch-stick curve gives about ±3 semitones of travel after attack. Instrument only. |
| **JE8086** · JP-8000/8080 | Two independently tuned notes using copies of the upper patch, with about ±2 semitones of travel after attack. MIDI tuning was tested with JP-8000 keyboard firmware 1.05. The FX audio inputs require complete JP-8080 rack firmware and remain unverified. |
| **88emu** | Preserves native voice allocation. Verified tuning profiles are SC-55mkII and SC-155mkII 1.01, SCC-1A 1.30 and old-board MT-32 1.07. Other board or firmware revisions need their own verified pitch hook. The graphical instrument has a stereo mix. Separate headless Sound Canvas CLAPs add four dry stereo groups. |

### Realtime performance and offline export

**Performance** stores realtime and export quality per instance. The DAW always receives audio at its project rate. The resampler skips filtering when a channel’s entire retained sample history is silent, so active release tails still pass through the filter.

| Instrument | Realtime processing | Offline export |
|---|---|---|
| **Osirus** | Firmware runs at 46,875 Hz. Faster and Ultrafast cap the DSP clock at 68% and 50%. | Full native rate with the realtime clock cap released. |
| **OsTIrus** | Full follows the closest supported project rate. Faster uses 32 kHz. Ultrafast uses 32 kHz with a 50% clock cap. | Full, 2× or 4× when the engine supports the exact multiple, up to 96 kHz. An unavailable multiplier falls back to Full. A rate change waits for held notes and audible tails to finish. |
| **Vavra / Xenia** | Fixed at 44.1 kHz and 40 kHz respectively. Faster and Ultrafast cap the DSP clock at 68% and 50%. | Full native rate and clock. |
| **NodalRed2x / JE8086 / 88emu** | Native engine clock. | Native processing. |

On a 13.4-second polyphonic lead passage, **Faster** reduced median process CPU time from 3.50 to 3.13 seconds on Osirus and from 10.66 to 7.14 seconds on OsTIrus. Lower clocks leave less headroom for demanding patches. Ultrafast sometimes used less total CPU while taking longer on individual audio callbacks. For firmware details, output routing, benchmark conditions and setup, see the [port guide and test notes](docs/mts-esp-plan.md).

[![CMake][s0]][l0] [![macOS and Linux plug-ins][s1]][l1] ![GPLv3][s2] [![Discord][s3]][l3]

[s0]: https://github.com/Tachy-Bunker/gearmulator-mtsesp/actions/workflows/cmake.yml/badge.svg
[l0]: https://github.com/Tachy-Bunker/gearmulator-mtsesp/actions/workflows/cmake.yml

[s1]: https://github.com/Tachy-Bunker/gearmulator-mtsesp/actions/workflows/plugin-builds.yml/badge.svg
[l1]: https://github.com/Tachy-Bunker/gearmulator-mtsesp/actions/workflows/plugin-builds.yml

[s2]: https://img.shields.io/badge/license-GPLv3-blue.svg

[s3]: https://img.shields.io/discord/829099347975208970?label=Discord
[l3]: https://discord.gg/WJ9cxySnsM

## Low Level Emulation of classic VA synths & effects of the late 90s/2000s

This project emulates the used ICs of various musical devices to run the original firmware - aka ROM - as audio plugins.

The supported plugin formats are [FST](https://github.com/pierreguillot/FTS), VST3, AU, [CLAP](https://cleveraudio.org/) and [LV2](https://lv2plug.in/).

Supported architectures: 64 bit x86 aka x64 and ARM aarch64 (Raspberry Pi, Apple Silicon). Note that 32 bit
architectures are not supported!

Platforms: Windows 7+, macOS 10.13+, Linux

At the moment, the following devices are supported:

* Osirus: Access Virus A,B,C
* OsTIrus: Access Virus TI/TI2/Snow
* Vavra: Waldorf microQ
* Xenia: Waldorf Microwave II/XT
* Nodal Red 2x: Clavia Nord Lead/Rack 2x
* JE-8086: Roland JP-8000
* 88emu: Roland MT-32 (both boards), CM-32L, CM-32P, CM-64, MV-30 and Sound Canvas family (SC-55, SC-88, SC-88pro, SC-8820, SC-8850 and variants)

### Compiling

The MTS-ESP client source is included in this repository. Use Git, CMake 3.22 or newer, and a C++17 compiler. Windows x64 builds have passed audio tests. GitHub Actions has built and packaged the Apple Silicon VST3 and CLAP plug-ins. Native DAW playback on macOS and Linux and a complete Linux build still need verification.

#### 1. Get the source and dependencies

On macOS, install full Xcode and CMake. On Ubuntu 24.04, install the build tools and development libraries:

```sh
sudo apt update
sudo apt install git build-essential cmake ninja-build pkg-config \
  libgl1-mesa-dev xorg-dev libasound2-dev libcurl4-openssl-dev \
  libjack-jackd2-dev libfreetype6-dev
```

On either platform, clone the fork with its pinned submodules:

```sh
git clone --recurse-submodules https://github.com/Tachy-Bunker/gearmulator-mtsesp.git
cd gearmulator-mtsesp
```

If you already cloned the repository, run `git submodule update --init --recursive` from its root.

#### 2. Build for your platform

**macOS** (Xcode):

```sh
cmake -S . -B build -G Xcode -Dgearmulator_BUILD_FX_PLUGIN=ON
cmake --build build --config Release --parallel 3
```

**Ubuntu 24.04** (Ninja):

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -Dgearmulator_BUILD_FX_PLUGIN=ON
cmake --build build --parallel 3
```

Both commands enable the mixer effects alongside the instruments. After building, locate the VST3 and CLAP products from the repository root:

```sh
find . \( -name '*MTS-ESP*.vst3' -o -name '*MTS-ESP*.clap' \) -print -prune
```

Copy each desired plug-in file or whole bundle to a folder your DAW scans, then rescan. For a playback check, load a suffixed instrument with compatible firmware, connect an MTS-ESP master, hold a chord and change the tuning.

#### cmake options

| Variable | Description | Default |
|--|--|--|
| gearmulator_BUILD_JUCEPLUGIN | Build Juce based audio plugins | on |
| gearmulator_BUILD_JUCEPLUGIN_CLAP | Build CLAP plugins | on |
| gearmulator_BUILD_JUCEPLUGIN_LV2 | Build LV2 plugins | on |
| gearmulator_BUILD_FX_PLUGIN | Additionally build FX versions of all plugins | off |

Additional options to select which devices to build:

| Variable | Description | Default |
|--|--|--|
| gearmulator_SYNTH_OSIRUS | Build Osirus | on |
| gearmulator_SYNTH_OSTIRUS | Build OsTIrus | on |
| gearmulator_SYNTH_VAVRA | Build Vavra | on |
| gearmulator_SYNTH_XENIA | Build Xenia | on |
| gearmulator_SYNTH_NODALRED2X | Build Nodal Red 2x | on |
| gearmulator_SYNTH_JE8086 | Build JE-8086 | on |
| gearmulator_SYNTH_88EMU | Build 88emu | on |
| gearmulator_COMPONENT_DSPBRIDGE | Build the DSPBridge server and the device plugins it loads | on |

### Join us on Discord

If you want to help or just want to follow the state of the project, feel free to join us on Discord: https://discord.gg/nMCPA25rFe

### Visit the original devs Homepage

[The Usual Suspects Website](https://dsp56300.com/)
