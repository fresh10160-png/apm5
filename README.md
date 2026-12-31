# APM-5

**It comes in two halves. [1. The firmware, for the FM-1](https://fresh10160-png.github.io/apm5/install/) · [2. The app, for the Android phone](https://github.com/fresh10160-png/apm5/releases/download/v0.5.0/APM-5-0.5.0.apk)**

> **Version 0.5.0 is a test version.** It runs in a simulator and on an emulated FM-1. Nobody has tried it on a real one yet.
> Coming from APM-5 0.3, put the new app on first and open it with the FM-1 connected, until it says that your patterns are kept. Only then install the firmware: it has room for 36 patterns, the others stay on the phone. Before it: [0.3.3](https://fresh10160-png.github.io/apm5/app/APM-5-0.3.3.apk), with [its firmware](https://fresh10160-png.github.io/apm5/firmware/apm-5-0.3.3.fwsc).
> New in 0.5.0: a cleaner, warmer mix, 36 patterns in place of 64, and a tune to make yourself, Back Room. Your own patterns and Songs stay. Where a Song of yours plays a factory pattern, it plays the one that has that number now.
> Please report what goes wrong in the [issues](https://github.com/fresh10160-png/apm5/issues).

An analog-modelling groovebox for the M-VAVE FM-1 and an Android phone, played as one instrument: the FM-1 makes all the sound
and plays alone too, the phone is the front panel. The first of the HALFBOX series, before
[TRIODE](https://github.com/fresh10160-png/triode) and [NEXT-8](https://github.com/fresh10160-png/next-8): old grooveboxes rebuilt as two halves.

[![APM-5: the front panel on a phone, the FM-1's screen beside it. Watch: one bar from nothing, two and a half minutes](site/img/film-play.jpg)](https://fresh10160-png.github.io/apm5/#watch)

**[Install](https://fresh10160-png.github.io/apm5/install/)** · **[Listen, watch, read](https://fresh10160-png.github.io/apm5/)** ·
**[Try it in the browser](https://fresh10160-png.github.io/apm5/emu/)** · **[Manual](https://fresh10160-png.github.io/apm5/manual/)** · **[All of the playground](https://ungiftedkids.github.io/)**

It follows Yamaha's AN200 of 2001 as its manuals describe it.

- Five analog-modelled voices, three rhythm tracks, sixteen steps, two Scenes to morph between, a four-track Free EG
- What you touch on the phone is under the FM-1's four knobs, and what you turn there moves on the phone
- 36 factory patterns, 36 of your own on the FM-1 and as many as you like on the phone; the voice, steps or rhythm of any of them copied into yours
- The synth's sound, or a rhythm track's, chosen by itself
- Pattern Select from the pads, Roll, ten Songs of 256 measures
- Thirteen effects, distortion, a three-band EQ
- Yamaha's published SysEx addresses; opens AN200 dumps, AN1x voices and MIDI files of patterns that you have, and backs up all you saved
- The bass drums, most snares, one tom and the plucked basses are made from public domain recordings, the other rhythm sounds are worked out here, the patterns are its own: no samples, patterns or code of Yamaha's

[The link](PROTOCOL.md) · [Who recorded the drums](app/samples/README.md) · [Licences](LICENSING.md)

## Tested

In fm1-base's simulator and on [fm1-emu](https://github.com/joakimeriksson/fm1-emu)'s emulation of the chip, with its caches
and timing: each of the 36 factory patterns played, 57 to 83 % load at its highest, no late blocks. The installer's page put it on an emulated FM-1 over SCAN-8, DCO-8 and an
earlier APM-5, through the update loader's own code. The app runs its tests against this firmware in the simulator. Earlier
versions have been played on a real FM-1 and phone; 0.5.0 has not been confirmed there yet, and none beside an AN200.

- Measured: the rhythm sounds, on Legowelt's single hits of the DX200, which has the same ones ([archive.org](https://archive.org/details/SAMPLES-Legowelt-YamahaDX200Samples)), and on P. J. Drongowski's recordings of an AN200 ([sandsoftwaresound.net](https://sandsoftwaresound.net/yamaha-an-200-crate-digging/)).
- Fitted to how 192 of Yamaha's AN1x voices are set: envelope times, LFO speeds, FM strength, resonance.
- Estimated: the filter's frequencies and exact curve, the distortion, the sound of the effects.

## What is where

| | |
|---|---|
| `app/` | the firmware: `dsp/engine.c` the sound and the sequencer, `app.c` panel, screen, MIDI, SysEx, the phone |
| `app/tools/` | makes the rhythm sounds (from the numbers in `drum_fit.py` and `drum_hits.py`, and the recordings in `app/samples/`) and the factory patterns |
| `app/tests/` | scripts for the simulator, the phone link (`phone.py`, `work.py`), measurements (`level.py`, `solo.py`) |
| `android/` | the app, in Kotlin |
| `site/` | the site: `make.py` |
| `base/` | [fm1-base](https://github.com/charlesvestal/fm1-base), a submodule |

## Build

    git clone --recursive https://github.com/fresh10160-png/apm5 && cd apm5
    base/tools/get_toolchain.sh; base/tools/setup_toolchain.sh   # see base/README.md
    ./build.sh                                                   # app/build/apm-5.fwsc
    ./build.sh --host && python3 app/tests/phone.py              # the simulator, the phone link
    cd android && gradle :app:assembleRelease :app:testReleaseUnitTest

The app signs with `APM5_KEY` and `APM5_PASS`, or with a debug key. The site: `./build.sh --release X.Y.Z`,
`./build.sh --web --release X.Y.Z` (Emscripten), then `site/demo.py DEMO.mp3` and `site/make.py X.Y.Z APK DEMO.mp3 FILM.mp4 OUT`.

## Licence

MPL-2.0 ([LICENSE](LICENSE), [LICENSING.md](LICENSING.md)). Built on fm1-base by Charles Vestal and felucca-bsp by Leo Kuroshita.
Yamaha, AN200, AN1x, M-VAVE and FM-1 are names of their owners; APM-5 is not affiliated with any of them. You install it at
your own risk.
