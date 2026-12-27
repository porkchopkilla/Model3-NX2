# Licenses of the parts

Model3NX2 as a whole is under the [GNU General Public License, version 3 or later](../LICENSE). Supermodel's own copy of the
license, with its notice, is in [LICENSE.txt](LICENSE.txt). The parts below keep their own licenses, all of which allow
this.

## The emulator

| Part | Authors | License |
| --- | --- | --- |
| [Supermodel](https://github.com/trzy/Supermodel) | © 2003-2025 The Supermodel Team (Bart Trzynadlowski, Nik Henson, Ian Curtis and contributors) | GPL 3.0 or later |
| [SuperModel NX](https://github.com/toniisound/supermodel-nx) | ToniiSound, with improvements by [Thorhax](https://github.com/Thorhax) | GPL 3.0 or later |
| Libretro-Supermodel ([libretro](https://github.com/libretro/Libretro-Supermodel), [sgiannop](https://github.com/sgiannop/Libretro-Supermodel)) | their contributors | GPL 3.0 or later |

What was changed for the Switch 2, and in which files, is in [DEVELOPMENT.md](DEVELOPMENT.md#changes-from-supermodel-nx).

## Source files in this repository

| Part | Where | License |
| --- | --- | --- |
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

## Pictures

- The icon and the logo were drawn for Model3NX2 and are under the same license as the rest.
- The small print in the banner is set in Montserrat by Julieta Ulanovsky and others (SIL Open Font License).
- The pictures in `Docs/media` show the games running, for illustration. What is in them belongs to the makers of the games.
  The bezels in them are by handsome_van and are not included.
- There are no ROMs, no BIOS files and no artwork of the games in this repository.
