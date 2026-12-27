<p align="center"><img src="Docs/media/banner.jpg" alt="Model3NX2: Sega Model 3 arcade games on the Nintendo Switch 2"></p>

**Model3NX2 runs Sega Model 3 arcade games on a Nintendo Switch 2 with homebrew (kaiHEN).**

Based on **[Supermodel](https://github.com/trzy/Supermodel)** by the Supermodel Team (Bart Trzynadlowski, Nik Henson, Ian
Curtis and contributors) and **[SuperModel NX](https://github.com/toniisound/supermodel-nx)** by ToniiSound.
[Full credits](#credits)

**[Download](https://github.com/porkchopkilla/Model3-NX2/releases/latest)** ·
[Install](#install) · [Where your files go](#where-your-files-go) · [GameShare](#gameshare-two-consoles-two-linked-cabinets) ·
[Bezels](#bezels) · [Build it yourself](#build-it-yourself) · [Manual](Docs/MANUAL.md) · [Changelog](CHANGELOG.md)

<p align="center"><img src="Docs/media/gameplay.gif" width="720" alt="Scud Race, Star Wars Trilogy Arcade and The Lost World running on a Switch 2"></p>
<p align="center"><sub>Scud Race, Star Wars Trilogy Arcade and The Lost World, recorded on a Switch 2.
<a href="https://github.com/porkchopkilla/Model3-NX2/releases/download/v1.0.0/Model3NX2_gameplay.mp4">Watch the whole video</a></sub></p>

> [!IMPORTANT]
> No games are included. Bring your own ROMs, and only use copies of games you own.

## Features

- **Linked cabinets over GameShare.** Your Switch 2 runs both cabinets, and a second console joins with a screen of its
  own. It needs no homebrew and no ROMs. [Read about the ban risk first](#ban-risk).
- **Gun games the way they were meant.** Aim with the gyro, or slide a Joy-Con 2 on its edge like a mouse.
- **Two players on one console**, with two controllers or one Joy-Con each.
- **60 FPS** in *The Lost World* (1080p) and *Dirt Devils* (900p), and at or near it in *Scud Race*, *Daytona USA 2*,
  *Virtual-On*, *The Ocean Hunter* and *Star Wars Trilogy* (handheld mode).
- **Bezels** beside the 4:3 picture: a set made for these games, the game's cover, or a built-in arcade design.
- **The controls on the screen** while a game loads, drawn for the controller you hold.
- **The right picture and controls for each game**, without setting anything up. You can still change everything, also
  while you play.
- **120 Hz screen with VRR** in handheld mode, and 3D that drops in resolution for a moment instead of stuttering.
- Save states, covers, nine themes with twenty accent colors, and an updater that offers new versions from this page.
- **Only the SD card is used.** Nothing is written to the console's own memory.

| Dirt Devils | With bezels beside the 4:3 picture |
| --- | --- |
| <img src="Docs/media/dirt-devils-title.jpg" alt="Dirt Devils, title screen"> | <img src="Docs/media/dirt-devils.jpg" alt="Dirt Devils with bezels beside the picture"> |

## GameShare: two consoles, two linked cabinets

Many Model 3 games were built to be linked: two cabinets side by side, one race. Model3NX2 runs both cabinets on your
Switch 2 and sends the second one to another console over the system's own GameShare. Each player has a screen, sound and
controls of their own, at 720p. It is off until you turn on **GameShare in linked cabinet games** in the settings.

| The steps are on the screen | Daytona USA 2, linked |
| --- | --- |
| <img src="Docs/media/gameshare-guide.jpg" alt="The steps for both consoles, on the screen"> | <img src="Docs/media/gameshare-linked.jpg" alt="Daytona USA 2: the two cabinets are linked"> |

### Ban risk

> [!WARNING]
> **Nintendo can ban either console for this, the second one too.** GameShare from homebrew is not something Nintendo
> allows. The second console may be at the greater risk if it is **not modded**: it is a normal, up-to-date console that
> stays in touch with Nintendo under someone's real account. A banned console loses Nintendo's online services. Only join
> with a console whose owner knows this and accepts it.

### Tested with

| | Console 1, the host | Console 2, the one that joins |
| --- | --- | --- |
| Console | Switch 2 with kaiHEN and Model3NX2 | Switch 2, retail, not modded |
| System version | 23.0.1 | 23.6.0 |
| Started from | *Orbitals*, a game that has GameShare | nothing: it joins from the HOME Menu |

Other system versions, a first-generation Switch as console 2, and playing in the dock have not been tried. **Decline any
system update on console 1**, as it can take kaiHEN away.

### Games that can be linked

| Played on two consoles | Should work, not tried yet |
| --- | --- |
| Daytona USA 2: Power Edition | Daytona USA 2: Battle on the Edge |
| Scud Race | Scud Race Plus |
| Sega Rally 2 | Spikeout: Final Edition |
| Le Mans 24 | |
| Dirt Devils | |
| Harley-Davidson & L.A. Riders | |
| Ski Champ | |
| Virtual-On: Oratorio Tangram | |
| Spikeout | |

**[GAMESHARE.md](GAMESHARE.md) goes through it step by step**, with the speed of each game and what to do if it does not
work.

## Gun games: gyro and mouse

| Aim with | How |
| --- | --- |
| **Gyro** | Point the Joy-Con at the screen like a TV remote. **L** or **R** centers the aim. |
| **Joy-Con 2 mouse** | Slide a loose Joy-Con 2 on its edge on a table or your leg. |
| **Stick** | As on any controller. |

Works in *The Lost World*, *L.A. Machineguns* and *The Ocean Hunter*, and for the flight stick of *Star Wars Trilogy
Arcade*. Each player chooses separately. A target at the start of a game and after every pause lines up the gyro. A
circle shows where each player aims in *The Lost World*. The others draw one of their own.

<p align="center"><img src="Docs/media/lost-world-two-players.jpg" width="720" alt="The Lost World with two players, a red and a green aim circle"></p>
<p align="center"><sub>The Lost World with two players. Red is player 1, green is player 2.</sub></p>

## Two players on one console

| Kind of game | Games |
| --- | --- |
| Gun games | The Lost World, L.A. Machineguns, The Ocean Hunter |
| Fighting | Virtua Fighter 3, Fighting Vipers 2 |
| Soccer | Virtua Striker 2 and its later versions |
| Handcar | Magical Truck Adventure |

Use two controllers, or one Joy-Con each: hold it sideways and press **SL** and **SR** in the controller screen. While a
game loads, the screen shows what every button does.

<p align="center"><img src="Docs/media/controls.jpg" width="720" alt="The controls of Daytona USA 2 on the screen while the game loads"></p>

## Install

You need a Switch 2 with **kaiHEN** and its homebrew menu.

1. Download `model3nx2.nro` from the [latest release](https://github.com/porkchopkilla/Model3-NX2/releases/latest) and
   copy it to `sdmc:/switch/model3nx2/`.
2. Copy your ROM zips to `sdmc:/switch/model3nx2/ROMs/`.
3. Hold **R** while you start a game, until the homebrew menu opens. This gives homebrew the full memory.
4. Start **Model3NX2** and choose a game. **+** opens the settings.

The first minutes of a game may stutter a little while the graphics driver prepares its shaders. They are kept for the
next time.

## Where your files go

```
sdmc:/switch/model3nx2/
├── model3nx2.nro
├── ROMs/       scud.zip, vf3.zip, daytona2.zip …
├── Covers/     scud.png, or Scud Race.png …          (optional)
├── Bezels/     scud.png, or a whole set as it comes  (optional)
├── NVRAM/      settings and records of the machines
├── Saves/      save states
├── Config/     Supermodel.ini
└── Log/        look here if something goes wrong
```

The other folders are made when you start it for the first time.

| Folder | What goes there | Names |
| --- | --- | --- |
| `ROMs` | Your ROM sets, zipped. Leave the zips closed. A version of a game also needs the zip of its main set. | As in MAME: `scud.zip` |
| `Covers` | A picture for the game list, PNG or JPEG. | The ROM name (`scud.png`) or the title (`Scud Race.png`). Covers from romM2NX are renamed by themselves. |
| `Bezels` | Artwork for beside the game, PNG or JPEG. | The ROM name, the title, or a whole set in its own folder |

**R** in the game list checks all your ROMs and says what is missing or damaged.

## Bezels

The bezels in the pictures on this page are the
**[SEGA Full Model 3 Bezel Set](https://forums.launchbox-app.com/files/file/4707-sega-full-model-3-bezel-set/)** by
**handsome_van** on the LaunchBox forum.

1. Make an account on the LaunchBox forum. It is free, and **the download does not work without one**.
2. Download the set and unpack it.
3. Copy the pictures, or the whole folder, to `sdmc:/switch/model3nx2/Bezels/`. They need no new names.

The set is not part of Model3NX2 and is not included here. It is handsome_van's work, with artwork that belongs to the makers of the
games. Without it you get the cover of the game or a built-in design in place of the black bars. With GameShare, the
second console shows your bezels too, without having the files. [How to use your own pictures](Docs/MANUAL.md#artwork-beside-the-game)

## Build it yourself

You need Linux with [devkitPro pacman](https://devkitpro.org/wiki/devkitPro_pacman) and the
[Switch 2 devkit](https://github.com/ouncebrew/ounce-devkit). `Makefile.switch2` names the packages it uses.

```sh
git clone https://github.com/porkchopkilla/Model3-NX2
cd Model3-NX2
make -f Makefile.switch2 -j$(nproc)
```

The result is `build/switch2/model3nx2.nro`. Run `make -f Makefile.switch2 clean` before you change an option:

| Option | What it does |
| --- | --- |
| `NXLINK=1` | Sends the log to your PC (`nxlink -s build/switch2/model3nx2.nro`) |
| `NO_JIT=1` | Leaves out the recompiler, to find out whether it is to blame for a bug |
| `DEBUG=1` | Builds with debug information |

[Docs/DEVELOPMENT.md](Docs/DEVELOPMENT.md) says what was changed and where.

## If something goes wrong

Open an [issue](https://github.com/porkchopkilla/Model3-NX2/issues) and attach the files from
`sdmc:/switch/model3nx2/Log/`: `Problem.log`, `System.log` and `Supermodel.log`. Say which game it was and what you did.
Logs of games that run well help, too. [How to report](CONTRIBUTING.md) ·
[More in the manual](Docs/MANUAL.md#if-something-goes-wrong)

Linking cabinets over the internet, or between two consoles that both run Model3NX2, is not supported.

## Credits

Model3NX2 is SuperModel NX 1.5.3, modified for the Switch 2 in December 2026. It would not exist without the people who
made the emulator and brought it to the Switch.

- **[Supermodel](https://www.supermodel3.com)**, the emulator itself: © 2003-2025 The Supermodel Team (Bart Trzynadlowski,
  Nik Henson, Ian Curtis and contributors).
- **[SuperModel NX](https://github.com/toniisound/supermodel-nx)** by ToniiSound: the Switch version this is based on, with
  its menus and recompiler. If you enjoy this, please support ToniiSound: the links are in the
  [original README](Docs/SuperModel-NX-README.md).
- **[Thorhax](https://github.com/Thorhax)**: improvements to SuperModel NX (sound, smoother rendering, render scale).
- **Libretro-Supermodel** by [libretro](https://github.com/libretro/Libretro-Supermodel) and
  [sgiannop](https://github.com/sgiannop/Libretro-Supermodel): the base of the ARM64 recompiler and of the cabinet setup.
- **[ouncebrew](https://github.com/ouncebrew)**: libounce, OunceVK (Mesa's NVK and Zink) and libkaihen.
- **[PPSSPP for Switch 2](https://github.com/XITRIX/ppsspp-nx2)** by XITRIX: showed how two copies of an emulator can share
  one GameShare session.
- **[ovrclock](https://github.com/Rodpad/ovrclock-tool)** by Rodpad: showed that the clock service works on the Switch 2.
  None of its code is used.
- **handsome_van**: the bezel set in the pictures.
- devkitPro and libnx, SDL2, Mesa, glad, Dear ImGui (Omar Cornut), Musashi (Karl Stenerud), zlib and minizip, stb_image
  (Sean Barrett), curl (Daniel Stenberg and others, [license](Docs/licenses/curl.txt)). The small print in the banner and the
  video is set in Montserrat by Julieta Ulanovsky and others (SIL Open Font License).

## License

[GNU General Public License, version 3 or later](LICENSE), like Supermodel and SuperModel NX. You may use, study, share and
change it. If you share a build, share the matching source with it, under the same license. The licenses of the libraries
and other parts are in [Docs/THIRD-PARTY.md](Docs/THIRD-PARTY.md).

Not affiliated with or endorsed by Sega or Nintendo. Sega, Model 3, Nintendo Switch and the titles of the games are
trademarks of their owners. The pictures show the games running in the emulator.
