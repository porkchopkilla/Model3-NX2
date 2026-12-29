# Development

Switch 2 code is behind `__SWITCH2__`. The Switch 1 build (`Makefile.switch`) still compiles.

## Build options

Run `make -f Makefile.switch2 clean` before changing one.

| Option | What it does |
| --- | --- |
| `NXLINK=1` | Sends the log to a PC |
| `NO_JIT=1` | Leaves out the recompiler |
| `DEBUG=1` | Debug information |

## Release

1. Set `APP_VERSION` in `Makefile.switch2` and write `RELEASE_NOTES.md`.
2. Build.
3. Make a release tagged `v` + version, with the notes as text and `model3nx2.nro` attached.

The updater offers the latest release to every console. It skips pre-releases.

## Changes from SuperModel NX

In `Src/OSD/Switch/` unless a path is given.

| Files | What for |
| --- | --- |
| `Makefile.switch2`, `Switch2/` | Build with libounce, OunceVK and libkaihen |
| `SwitchJit.c`, `Src/CPU/PowerPC/Jit/` | Recompiled code through kaiHEN |
| `SwitchPlatform.cpp`, `LogFiles.cpp`, `Src/OSD/Logger.cpp` | SD card folder, threads, logs |
| `SwitchAim.cpp`, `AimMath.h`, `RawGyro.cpp` | Gyro and mouse aiming, calibration |
| `SightMatch.cpp`, `GameButtons.cpp` | Circle matching, controls for each game |
| `CabinetSetup.h`, `Model2Cabinet.cpp`, `Model2Settings.h` | Automatic cabinet setup |
| `InGameMenu.cpp`, `GameSettings.cpp`, `ControllerTab.cpp`, `ButtonsTab.cpp`, `PlayOptions.cpp`, `Rows.cpp`, `Themes.cpp`, `Covers.cpp`, `CoverNames.cpp`, `Src/OSD/SDL/Gui.cpp` | Menus |
| `ControllerScreen.cpp`, `ControlsScreen.cpp`, `MenuPads.cpp`, `SwitchPads.cpp`, `PadLayout.h` | Controllers |
| `WheelFeel.h`, `Rumble.cpp` | Rumble from the wheel's drive board |
| `GamePresets.cpp`, `DynamicScale.h`, `SwitchProfile.cpp`, `SwitchDisplay.cpp`, `DockedBoost.cpp` | Picture presets, resolution scaling, 120 Hz, docked clocks |
| `SideArt.cpp`, `SidePicture.cpp`, `Src/OSD/SDL/Crosshair.cpp` | Bezels, aim circle |
| `GameShare.cpp`, `Guest*.cpp`, `GpuSession.cpp`, `CabinetLink.cpp`, `SoundPace.h` | Second cabinet for GameShare |
| `StartAnew.cpp`, `Handover.cpp`, `ThreadStacks.c` | Back to the game list after a game |
| `Updater.cpp`, `UpdateScreen.cpp`, `ReleaseInfo.h` | Updater |
| `Src/Model3/TextureUploads.h`, `Src/Graphics/New3D/` | Fewer texture uploads, GPU timing |

## Model 2

From Supermodel (December 2026). Main changes, mostly for speed:

- The main board, the sound board and the picture each run on their own thread (`Src/Model2/Model2.cpp`). Switch 1 has no thread for the picture.
- Faster SHARC interpreter (`Src/CPU/SHARC/SHARCFast.inl`).
- Waiting loops of the SHARC and i960 are skipped.
- `Src/Model2`, `Src/CPU/I960`, `MB86233`, `MB86235` and `SHARC` are built without fast math. The games need exact rounding.
- Linked boards talk to each other inside the program (`Src/Model2/Model2Comm.cpp`).
