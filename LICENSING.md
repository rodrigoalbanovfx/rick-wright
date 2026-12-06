# Licensing

**Rick Wright** is a fork of OberVave 3.6.1 and is free software under the same licence, the GNU General Public
License, version 3 only (`GPL-3.0-only`, full text in `LICENSE`). It is a non-commercial tribute to the keyboards of
Richard Wright; it is not made or endorsed by Pink Floyd, by any of the instrument makers named below, or by the
authors of OberVave. Everything in the tables below still applies to the parts taken over from OberVave; Rick
Wright's own parts are the first row. The text after the tables is OberVave's own.

OberVave is free software under the GNU General Public License, version 3 only (`GPL-3.0-only`, full text in
`LICENSE`). You may use, study, change and share it. If you give someone a firmware built from it, give them its
complete source under the same licence too.

## Who made what

| | |
| --- | --- |
| Rick Wright: the engines `firmware/src/rw_poly.h` (POLY, 0.6: written from scratch, in place of OberVave's voice), `rw_dsp.h` (its oscillators, filters and shapers, from the textbook models), `firmware/gen/rw_tables.h` and `tools/rw_tables.py` (their tables), `rw_lead.h`, `rw_strings.h`, `rw_drums.h`; the effects, the output's limiter and the master `rw_fx.h` (0.7: its own designs in place of OberVave's `obv_fx.h` - a room reverb on a network of eight delay lines, a tape echo, a bucket-brigade style chorus, the drive send, the limiter, the master's filter, drive and compressor); the parameter table `rw_params.h` (0.8: a sound's values, their ranges, units and laws, in place of OberVave's `obv_params.h` - no law of chorus, echo, reverb or voice is OberVave's any more), the bank `firmware/bank/factory.txt` with `tools/rw_bank.py` and `firmware/gen/rw_bank.h`, the conversion of sounds saved by 0.2 - 0.7 `rw_old.h` with `tools/rw_migrate.py` and `firmware/gen/rw_migrate.h`; the engine selector and dispatch, the render meter, the ENGINE page, the splash, the storage tags and the package identity in `obv_engine.h`, `obervave.c`, `obv_ui.h`, `platform.c`, `tools/build.py` (each file's header lists its changes and their date) | Copyright (C) 2026 Rodrigo Albano, on OberVave 3.6.1 and its platform (the rows below) |
| The platform: `firmware/hal/`, `firmware/loader/`, `crt0.S`, `app.ld`, `firmware/src/` (`usb.c`, `midi_uart.c` (the TRS MIDI IN; its fix from Felucca Salt by ChanceTheMaker, found by keremimo), `ota.c`, `recovery.c`, `lcd.c`, `gfx.c`, `libc.c`, `bootguard.h`, `uac_fir.h`), `tools/` | Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments ([Felucca](https://github.com/hugelton/Felucca)), with the changes of [SLOOP](https://github.com/isod89/sloop-fm1) (isod89) |
| The platform's wiring `platform.c`, the host mode `tests/`, the docs, the build (`build.sh`, `tools/build.py`) | zvenson, as [Dinghy](https://github.com/zvenson/dinghy) |
| The update loader's screen: `firmware/loader/ldr_screen.c`, `tests/ldr_screen_test.c` | Copyright (C) 2026 zvenson (the Firmware Hub's look); the idea, a loader that draws, its 5 x 7 letters and the order of things from [Skiff](https://github.com/illuminus5/skiff) by illuminus5, GPL-3.0 |
| The synth: `firmware/src/obervave.c`, `obv_*.h` (what is left of them; 0.8 removed `obv_params.h`, `obv_patches.h`, `firmware/gen/obv_tables.h` and `tools/gen_tables.py`), the screen, the video (`video/`) | Copyright (C) 2026 zvenson |
| The SMK-37 board layer: `firmware/hal/smk_input.h`, `fm1_flash_map.h`, the SMK-37 parts of `fm1_cc.h`, `fm1_flash.h`, `fm1_lcd_hw.h`, `lcd.c`, `ota.c`, `bootguard.h`, `firmware/loader/`, `tools/fm1pkg_make.py`, `tools/fm1_install.py`, `tools/build.py`; `firmware/src/smk_wheel.h`; `tests/ota_test.c`, `ldr_test.c`, `install_test.py`, `smk_wheel_test.c`, `smk_pkg_test.py` | Copyright (C) 2026 M. Geisler (genkigenki/makkuro), from [genkigenki/sloop-fm1](https://github.com/genkigenki/sloop-fm1) branch `smk37` (the reference port of the [fm1-to-smk37](https://github.com/genkigenki/fm1-to-smk37) kit), on the platform above |
| The browser simulator: `web/sim/` (`sim.c`, `worklet.js`, `sim.js`, `index.html`, `sim.css`, `build.sh`), its build in `docs/sim/`, `tests/sim_test.mjs` | Copyright (C) 2026 zvenson; the pattern (the firmware's sources in an AudioWorklet, the device's clock run by the audio) follows the web simulators of [Makkuro37](https://github.com/genkigenki/Makkuro37) (M. Geisler) and [winampFM](https://github.com/hericdk/winampFM) (hericdk), both GPL-3.0 |
| OberVave on the SMK-37: `firmware/src/obv_smk.h`, `smk_store.h`, the SMK-37 parts of `platform.c`, `obervave.c`, `obv_engine.h`, the pad event queue in `smk_input.h`, `tests/smk_ui_test.py`, `tests/smk/`, `tests/smk_flash_test.c`, `tests/run_tests.sh`, `SMK37.md`, `smk37-port.yaml` | Copyright (C) 2026 zvenson |

## Third-party material

| What | Licence | Where |
| --- | --- | --- |
| Terminus font 8x16 (ter-u16n), rendered into `firmware/gen/felucca_font.h` | SIL OFL 1.1 | `assets/fonts/Terminus-LICENSE.txt` |
| The screen mirror: `firmware/src/screen_mirror/` (`screen_mirror.c`, `.h`), Copyright (c) 2026 Patrick F. Kellogg – OberVave's screen to his [FM-1 Mirror](https://github.com/pfkellogg/fm1-mirror) app; the glue `obv_mirror.h` and the hooks in `lcd.c` are zvenson's | MIT | `firmware/src/screen_mirror/LICENSE` |
| URW Bookman Demi and Inter SemiBold, as outlines in `assets/logo*.svg` (made by `tools/make_logo.py`) | URW base35 licence (AGPL-3.0 with the font-embedding exception), SIL OFL 1.1 | <https://github.com/ArtifexSoftware/urw-base35-fonts>, <https://rsms.me/inter/> |
| Zig (`zig cc`, MIT) and Binaryen's `wasm-opt` (Asyncify, Apache-2.0) build `docs/sim/obervave.wasm`; neither is in this tree | MIT, Apache-2.0 | <https://ziglang.org>, <https://github.com/WebAssembly/binaryen> |
| JieLi AC79 SDK: `uboot.boot`, `cfg_tool.bin`, `eq_cfg_hw.bin` are read from your SDK checkout at build time and placed in the package; no SDK files are in this tree | Apache-2.0 | <https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK> |

## Trademarks

"Pink Floyd" and the names of its members and songs belong to their owners; "Minimoog", "Moog", "Solina", "ARP",
"Hammond", "Leslie", "EMS", "VCS3", "Prophet-5" and "Binson Echorec" are names of their owners. Rick Wright's engines
are written from scratch after how those instruments are known to work and contain no code, samples or data of
theirs; the names describe a manner, nothing more.

"Felucca" and "Hügelton Instruments" are names of Hügelton Instruments; "M-VAVE", "FM-1", "SMK-37", "MKE-P37" and
"Starrykey" belong to their owners. OberVave is inspired by the classic 8-voice poly synths of 1979-84; "Oberheim", "OB-X" and "OB-8" are
trademarks of their owner. OberVave is not made or endorsed by any of them, and none of these marks appear in the
firmware itself.
