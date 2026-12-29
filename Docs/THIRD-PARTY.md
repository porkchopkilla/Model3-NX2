# Licenses and credits

Model3NX2 is under the [GPL 3.0 or later](../LICENSE). [LICENSE.txt](LICENSE.txt) is Supermodel's own copy with its notice. The parts below keep their own licenses.

## The emulator

| Part | Authors | License |
| --- | --- | --- |
| [Supermodel](https://github.com/trzy/Supermodel) | © 2003-2025 The Supermodel Team (Bart Trzynadlowski, Nik Henson, Ian Curtis and contributors) | GPL 3.0 or later |
| [SuperModel NX](https://github.com/toniisound/supermodel-nx) | ToniiSound, with improvements by [Thorhax](https://github.com/Thorhax) | GPL 3.0 or later |
| Libretro-Supermodel ([libretro](https://github.com/libretro/Libretro-Supermodel), [sgiannop](https://github.com/sgiannop/Libretro-Supermodel)) | their contributors | GPL 3.0 or later |

The recompiler and the automatic cabinet setup (EEPROM layouts, checksums, calibration values) build on Libretro-Supermodel. Changes for the Switch 2 are listed in [DEVELOPMENT.md](DEVELOPMENT.md).

## Source files in this repository

| Part | Where | License |
| --- | --- | --- |
| Supermodel's Model 2 emulation and sound chips, with code of [MAME](https://www.mamedev.org) by Olivier Galibert, R. Belmont, ElSemi, Angelo Salese, Matthew Daniels, Ville Linde, Aaron Giles and others | `Src/Model2`, `Src/Model1`, `Src/CPU/I960`, `MB86233`, `MB86235`, `SHARC`, `Src/Sound`: each file names them | GPL 3.0 or later as a whole; the code of MAME is under the [BSD 3-clause license](licenses/mame.txt) |
| ymfm, © Aaron Giles | `Src/Pkgs/ymfm` | [BSD 3-clause](licenses/ymfm.txt) |
| Dear ImGui, © Omar Cornut | `Src/Pkgs/imgui` | [MIT](licenses/imgui.txt) |
| stb_image, Sean Barrett | `Src/Pkgs/stb_image.h` | MIT or public domain, in the file |
| minimp3 | `Src/Pkgs/minimp3.h` | CC0, in the file |
| TinyXML-2, Lee Thomason | `Src/Pkgs/tinyxml2.*` | zlib, in the file |
| minizip, © Gilles Vollant and others | `Src/Pkgs/unzip.*`, `ioapi.*` | zlib, in the files |
| GLEW | `Src/Pkgs/glew.c`, `deps/windows` (not used on the Switch) | BSD and MIT, in the files |
| Musashi, Karl Stenerud | `Src/CPU/68K/Musashi` | GPL 3.0 or later, with his permission: see the files |
| glad | `Src/OSD/Switch/glad` | (WTFPL or CC0) and Apache 2.0, in the files |
| ugui, © Achim Döbler | `deps/ugui` (libretro version only) | [in the folder](../deps/ugui/LICENSE.md) |

## Libraries in the .nro

| Part | License |
| --- | --- |
| [libounce](https://github.com/ouncebrew/libounce), © libounce contributors | [ISC](licenses/libounce.txt) |
| libnx, © libnx Authors | [ISC](licenses/libnx.txt) |
| libkaihen, © kaiHEN contributors | [ISC](licenses/libkaihen.txt) |
| Mesa with OunceVK (NVK and Zink) | MIT, some files others: [Mesa's list](https://docs.mesa3d.org/license.html) |
| SDL2, © Sam Lantinga | [zlib](licenses/SDL2.txt) |
| curl, © Daniel Stenberg and others | [curl](licenses/curl.txt) |
| zlib, © Jean-loup Gailly and Mark Adler | [zlib](licenses/zlib.txt) |
| mimalloc, © Microsoft Corporation, Daan Leijen | [MIT](licenses/mimalloc.txt) |

## Projects that helped

| Project | What it showed |
| --- | --- |
| [PPSSPP for Switch 2](https://github.com/XITRIX/ppsspp-nx2), XITRIX. © PPSSPP Project, GPL 2.0 or later | Two copies of an emulator in one program for GameShare, and sharing OunceVK's graphics session |
| [MAME](https://www.mamedev.org), Ariane Fugmann | How the Model 2 communication board works |
| [ovrclock](https://github.com/Rodpad/ovrclock-tool), Rodpad | The clock service on the Switch 2 |
| [sm2-emu](https://github.com/dmanlfc/sm2-emu), dmanlfc and njz3 | Drive board commands, settings checksums, where some gun games draw their sights |
| [m2-hle2](https://github.com/biggestsonicfan/m2-hle2), biggestsonicfan | Drive board commands, link settings |
| [daytona-arcade-recomp](https://github.com/alphanu1/daytona-arcade-recomp), alphanu1 | Drive board commands |
| [BFF_gameassets](https://github.com/njz3/BFF_gameassets), njz3 | Where the Model 2 games keep their link settings |
| [Batocera's lightgun calibrations](https://github.com/batocera-linux/lightguns-games-precalibrations) | Where Behind Enemy Lines keeps its calibration |

No code or files of ovrclock, sm2-emu, m2-hle2, daytona-arcade-recomp, BFF_gameassets or Batocera are used.

## Pictures

- Icon and logo: made for Model3NX2, same license.
- Banner text: Montserrat by Julieta Ulanovsky and others (SIL Open Font License).
- Screenshots in `Docs/media` belong to the makers of the games. The bezels in them are by handsome_van and not included.
- No ROMs, BIOS files or game artwork are in this repository.
