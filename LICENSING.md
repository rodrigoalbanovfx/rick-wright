# Licensing

**Rick Wright** is free software under the GNU General Public License, version 3 only (`GPL-3.0-only`, full text
in `LICENSE`). You may use, study, change and share it. If you give someone a firmware built from it, give them
its complete source under the same licence too. It is a non-commercial tribute to the keyboards of Richard Wright;
it is not made or endorsed by Pink Floyd or by any of the instrument makers named below.

Originally forked from OberVave 3.6.1 by zvenson.

## Who made what

| | |
| --- | --- |
| The instrument: `firmware/src/rickwright.c` and every `rw_*.h` (the voices `rw_poly.h`, `rw_lead.h`, `rw_strings.h`, `rw_drums.h` on `rw_dsp.h`; the effects, limiter and master `rw_fx.h`; the mixer `rw_mix.h`; notes, clock and arpeggiators `rw_engine.h`; the loops `rw_seq.h`, `rw_loops.h`; scale, chords and tunings `rw_scale.h`; the parameter table `rw_params.h`; the storage and the conversion of older data `rw_store.h`, `rw_old.h`; the backup over USB `rw_backup.h` with its page `tools/rw_backup.html` and tests `tests/rw_backup_test.c`, `tests/rw_backup_page_test.mjs`; the screen `rw_ui.h`, `rw_curves.h`, `rw_scene.h`, `rw_pages.h`), the bank `firmware/bank/factory.txt`, the generators `tools/rw_tables.py`, `tools/rw_bank.py`, `tools/rw_migrate.py` and what they write in `firmware/gen/rw_*.h`; the package identity and the render meter's hooks in `platform.c` and `tools/build.py` | Copyright (C) 2026 Rodrigo Albano |
| The platform: `firmware/hal/`, `firmware/loader/`, `crt0.S`, `app.ld`, `firmware/src/` (`usb.c`, `midi_uart.c` (the TRS MIDI IN; its fix from Felucca Salt by ChanceTheMaker, found by keremimo), `ota.c`, `recovery.c`, `lcd.c`, `gfx.c`, `libc.c`, `bootguard.h`, `uac_fir.h`), `tools/` | Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments ([Felucca](https://github.com/hugelton/Felucca)), with the changes of [SLOOP](https://github.com/isod89/sloop-fm1) (isod89) |
| The platform's wiring `platform.c`, the host simulator and the platform's tests in `tests/`, the build (`build.sh`, `tools/build.py`), `smk_store.h` | Copyright (C) 2026 zvenson, as [Dinghy](https://github.com/zvenson/dinghy) and the fork's origin |
| The update loader's screen: `firmware/loader/ldr_screen.c`, `tests/ldr_screen_test.c` | Copyright (C) 2026 zvenson; the idea, a loader that draws, its 5 x 7 letters and the order of things from [Skiff](https://github.com/illuminus5/skiff) by illuminus5, GPL-3.0 |
| The SMK-37 board layer (not built by Rick Wright, kept with the platform): `firmware/hal/smk_input.h`, `fm1_flash_map.h`, the SMK-37 parts of `fm1_cc.h`, `fm1_flash.h`, `fm1_lcd_hw.h`, `lcd.c`, `ota.c`, `bootguard.h`, `firmware/loader/`, `tools/fm1pkg_make.py`, `tools/fm1_install.py`, `tools/build.py`; `tests/ota_test.c`, `ldr_test.c`, `install_test.py`, `smk_pkg_test.py`, `smk_flash_test.c` | Copyright (C) 2026 M. Geisler (genkigenki/makkuro), from [genkigenki/sloop-fm1](https://github.com/genkigenki/sloop-fm1) branch `smk37`, and zvenson |

## Third-party material

| What | Licence | Where |
| --- | --- | --- |
| Terminus font 8x16 (ter-u16n), rendered into `firmware/gen/felucca_font.h` | SIL OFL 1.1 | `assets/fonts/Terminus-LICENSE.txt` |
| JieLi AC79 SDK: `uboot.boot`, `cfg_tool.bin`, `eq_cfg_hw.bin` are read from your SDK checkout at build time and placed in the package; no SDK files are in this tree | Apache-2.0 | <https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK> |

## Trademarks

"Pink Floyd" and the names of its members and songs belong to their owners; "Minimoog", "Moog", "Solina", "ARP",
"Hammond", "Leslie", "EMS", "VCS3", "Prophet-5" and "Binson Echorec" are names of their owners. Rick Wright's engines
are written from scratch after how those instruments are known to work and contain no code, samples or data of
theirs; the names describe a manner, nothing more.

"Felucca" and "Hügelton Instruments" are names of Hügelton Instruments; "M-VAVE", "FM-1", "SMK-37", "MKE-P37" and
"Starrykey" belong to their owners. Rick Wright is not made or endorsed by any of them.
