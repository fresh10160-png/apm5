# APM-5

An M-VAVE FM-1 and an Android phone as one analog-modelling groovebox, on the documented structure of the Yamaha AN200.

![A phone with APM-5's panel, joined by a cable to the FM-1's screen](docs/img/poster.jpg)

**[Install](https://fresh10160-png.github.io/apm5/install/)** the firmware and the app from one page ·
**[Try the FM-1 half in the browser](https://fresh10160-png.github.io/apm5/emu/)** ·
**[Manual](https://fresh10160-png.github.io/apm5/manual/)**

- Five analog-modelled voices, three rhythm tracks, a 16-step sequencer, two Scenes to morph between, a four-track Free EG.
- The AN200's way of working: 64 patterns to start from, the voice, steps or rhythm of any of them copied into yours, Pattern Select from the keys, Roll, ten Songs of 256 measures. The synth's sound can also be chosen by itself.
- Both halves hold the same pattern: a knob turned on one moves on the other, and the FM-1's knobs follow the section touched on the phone ([PROTOCOL.md](PROTOCOL.md)).
- Yamaha's published SysEx addresses. The app opens AN200 pattern dumps, AN1x voices and MIDI files of patterns that you have, and backs up all you saved.
- The bass drums and plucked basses are public domain recordings ([who made them](app/samples/README.md)); the other rhythm sounds are synthesised, and all 64 patterns are APM-5's own. No samples, patterns or code of Yamaha's are here.

## What is where

| | |
|---|---|
| `app/` | the firmware: `dsp/engine.c` the sound and the sequencer, `app.c` panel, screen, MIDI, SysEx, the phone |
| `app/tools/` | makes the rhythm sounds (from the numbers in `drum_fit.py` and `drum_hits.py`, and the recordings in `app/samples/`) and the factory patterns |
| `app/tests/` | scripts for the simulator, the phone link (`phone.py`, `work.py`), measurements (`level.py`, `solo.py`) |
| `android/` | the app, in Kotlin |
| `site/` | the site: `make.py` |
| `base/` | [fm1-base](https://github.com/charlesvestal/fm1-base), a submodule |

## Tested

In fm1-base's simulator and on [fm1-emu](https://github.com/joakimeriksson/fm1-emu)'s emulation of the chip at 360 MHz: 21 % load with five
voices held over a playing pattern, no late blocks. The installer's page put it on an emulated FM-1 over SCAN-8, DCO-8 and an
earlier APM-5, through the update loader's own code. The app runs its tests against this firmware in the simulator. Not yet on
a real FM-1 or phone, and never beside an AN200.

- Measured: the rhythm sounds, on Legowelt's single hits of the DX200, which has the same ones ([archive.org](https://archive.org/details/SAMPLES-Legowelt-YamahaDX200Samples)), and on P. J. Drongowski's recordings of an AN200 ([sandsoftwaresound.net](https://sandsoftwaresound.net/yamaha-an-200-crate-digging/)).
- Fitted to how 192 of Yamaha's AN1x voices are set: envelope times, LFO speeds, FM strength, resonance.
- Estimated: the filter's frequencies and exact curve, the distortion, the sound of the effects.

## Build

    git clone --recursive https://github.com/fresh10160-png/apm5 && cd apm5
    base/tools/get_toolchain.sh; base/tools/setup_toolchain.sh   # see base/README.md
    ./build.sh                                                   # app/build/apm-5.fwsc
    ./build.sh --host && python3 app/tests/phone.py              # the simulator, the phone link
    cd android && gradle :app:assembleRelease :app:testReleaseUnitTest

The app signs with `APM5_KEY` and `APM5_PASS`, or with a debug key. The site: `./build.sh --release X.Y.Z`,
`./build.sh --web --release X.Y.Z` (Emscripten), then `site/make.py X.Y.Z APK DEMO.mp3 OUT`.

## Licence

MPL-2.0 ([LICENSE](LICENSE), [LICENSING.md](LICENSING.md)). Built on fm1-base by Charles Vestal and felucca-bsp by Leo Kuroshita.
Yamaha, AN200, AN1x, M-VAVE and FM-1 are names of their owners; APM-5 is not affiliated with any of them. You install it at
your own risk.
