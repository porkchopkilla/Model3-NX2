<p align="center"><img src="Docs/media/banner.jpg" alt="Model3NX2"></p>

Play Sega Model 3 and Model 2 arcade games on a Nintendo Switch 2 with kaiHEN.

Port of [Supermodel](https://github.com/trzy/Supermodel) and [SuperModel NX](https://github.com/toniisound/supermodel-nx). See [credits](#credits).

**[Download](https://github.com/porkchopkilla/Model3-NX2/releases/latest)** · [Install](#install) · [Compatibility](COMPATIBILITY.md) · [GameShare](GAMESHARE.md) · [Troubleshooting](TROUBLESHOOTING.md) · [Changelog](CHANGELOG.md)

<p align="center"><img src="Docs/media/gameplay.gif" width="720" alt="Scud Race, Star Wars Trilogy Arcade and The Lost World on a Switch 2"></p>
<p align="center"><a href="Docs/media/gameplay.mp4">Full video</a></p>

## Features

- Model 3 and Model 2 games in one list
- Two linked cabinets on two consoles with [GameShare](GAMESHARE.md) (read the ban warning first)
- Gyro or Joy-Con 2 mouse aiming, for one or two players
- Rumble in racing games
- 120 Hz VRR in handheld mode
- Picture and controls already set for each game
- Save states, covers, bezels, themes and a built-in updater
- Only writes to the SD card

If the aim feels off, or the game's circle isn't where you point, see [Aiming](TROUBLESHOOTING.md#aiming) in Troubleshooting. It shows how to calibrate the gyro and match the circle.

| | |
| --- | --- |
| <img src="Docs/media/dirt-devils.jpg" alt="Dirt Devils with bezels"> | <img src="Docs/media/lost-world-two-players.jpg" alt="The Lost World with two players"> |
| <img src="Docs/media/gameshare-guide.jpg" alt="Joining over GameShare"> | <img src="Docs/media/controls.jpg" alt="Controls shown while a game loads"> |

## Install

1. Put `model3nx2.nro` in `/switch/model3nx2/` on the SD card.
2. Put your ROM zips in `/switch/model3nx2/ROMs/`, named like in MAME (`scud.zip`).
3. Hold **R** while starting any game to open the homebrew menu, then start Model3NX2.

No games are included.

| Button | What it does |
| --- | --- |
| **+** in the game list | Settings |
| **R** in the game list | Check your ROMs |
| **−** and **+** in a game | Pause menu |

Covers go in `Covers/` and bezels in `Bezels/`, named like the ROM. A bezel set can go in as it is. handsome_van made full bezel sets for [Model 3](https://forums.launchbox-app.com/files/file/4707-sega-full-model-3-bezel-set/) and [Model 2](https://forums.launchbox-app.com/files/file/4730-sega-full-model-2-bezel-set/). You need a free LaunchBox account to download them.

## Compatibility

35 of 60 games tested on a real Switch 2 so far, all at full speed. 17 of them also work linked over GameShare.

**[See the full list](COMPATIBILITY.md)**

## Build

Needs Linux, [devkitPro pacman](https://devkitpro.org/wiki/devkitPro_pacman) and the [Switch 2 devkit](https://github.com/ouncebrew/ounce-devkit).

```sh
git clone https://github.com/porkchopkilla/Model3-NX2
cd Model3-NX2
make -f Makefile.switch2 -j$(nproc)
```

The result is `build/switch2/model3nx2.nro`.

## Credits

Based on SuperModel NX 1.5.3, modified for the Switch 2 in December 2026.

- [Supermodel](https://www.supermodel3.com): the Supermodel Team (Bart Trzynadlowski, Nik Henson, Ian Curtis and contributors)
- [SuperModel NX](https://github.com/toniisound/supermodel-nx): ToniiSound. If you like this, [support ToniiSound](https://ko-fi.com/toniisound)
- [Thorhax](https://github.com/Thorhax): improvements to SuperModel NX
- [MAME](https://www.mamedev.org): the Model 2 emulation is based on its code
- Libretro-Supermodel ([libretro](https://github.com/libretro/Libretro-Supermodel), [sgiannop](https://github.com/sgiannop/Libretro-Supermodel)): base of the recompiler and cabinet setup
- [ouncebrew](https://github.com/ouncebrew): libounce, OunceVK and libkaihen
- [PPSSPP for Switch 2](https://github.com/XITRIX/ppsspp-nx2): XITRIX, how two copies of an emulator can share GameShare
- Claude (Anthropic): coding collaborator
- handsome_van: the bezels in the pictures

Libraries, licenses and other projects that helped: [THIRD-PARTY.md](Docs/THIRD-PARTY.md)

## License

[GPL 3.0 or later](LICENSE). Not affiliated with Sega or Nintendo.
