# Licensing

APM-5 is under the Mozilla Public License 2.0 (`LICENSE`), file by file: share your changes to a file under the same
licence.

| What | Origin | Licence |
| --- | --- | --- |
| `app/`, `android/`, `site/`, `docs/` | APM-5 | MPL-2.0 |
| `base/`, a git submodule: the platform, the simulator, the installer and the build | [fm1-base](https://github.com/charlesvestal/fm1-base) and [felucca-bsp](https://github.com/hugelton/felucca-bsp) | MPL-2.0; other parts as `base/LICENSING.md` lists them |
| Fonts: Barlow Semi Condensed, Terminus | `base/assets/fonts/` | SIL OFL 1.1 |
| Font: Michroma, a part of it, in the app | [The Michroma Project Authors](https://github.com/googlefonts/Michroma-font) | SIL OFL 1.1 (`android/licences/Michroma-OFL.txt`) |
| `app/samples/`: the bass drums, most snares, one tom and three plucked basses | ten makers, named in `app/samples/README.md` | CC0 1.0; one of them the Unlicense |
| `uboot.boot`, `cfg_tool.bin`, `eq_cfg_hw.bin`, put in the package at build time | [JieLi AC79 SDK](https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK) | Apache-2.0 |

The other rhythm sounds are computed (`app/tools/make_drums.py`, `app/tools/outline.py`) and the factory patterns written for APM-5
(`app/tools/make_patterns.py`). The parameter layout and the SysEx addresses follow Yamaha's published manuals; no samples,
patterns or code of Yamaha's are used.
