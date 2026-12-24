# Licensing

APM-5 is under the Mozilla Public License 2.0 (`LICENSE`), file by file: share your changes to a file under the same
licence.

| What | Origin | Licence |
| --- | --- | --- |
| `app/`, `android/`, `site/`, `docs/` | APM-5 | MPL-2.0 |
| `base/`, a git submodule: the platform, the simulator, the installer and the build | [fm1-base](https://github.com/charlesvestal/fm1-base) and [felucca-bsp](https://github.com/hugelton/felucca-bsp) | MPL-2.0; other parts as `base/LICENSING.md` lists them |
| Fonts: Barlow Semi Condensed, Terminus | `base/assets/fonts/` | SIL OFL 1.1 |
| `uboot.boot`, `cfg_tool.bin`, `eq_cfg_hw.bin`, put in the package at build time | [JieLi AC79 SDK](https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK) | Apache-2.0 |

The rhythm sounds are computed from formulas (`app/tools/make_drums.py`) and the factory patterns written for APM-5
(`app/tools/make_patterns.py`). The parameter layout and the SysEx addresses follow Yamaha's published manuals; no samples,
patterns or code of any instrument are used.
