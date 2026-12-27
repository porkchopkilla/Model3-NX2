# Model3NX2: for developers

How to build it is in the [README](../README.md#build-it-yourself).

## Publishing a version

1. Set `APP_VERSION` in `Makefile.switch2`, write `RELEASE_NOTES.md` and build.
2. Make a release with the same number as its tag (`v1.0.0`), the notes as its text, and `model3nx2.nro` as a file.
3. Publish it. Consoles are offered it from then on.

The notes are shown on the console, too, so keep them short. Pre-releases are not offered.

## Changes from SuperModel NX

All Switch 2 changes are behind `__SWITCH2__`, so the Switch 1 build is unaffected.
- `Makefile.switch2`: builds against libounce, OunceVK (OpenGL through Zink) and libkaihen.
- `Src/OSD/Switch/SwitchJit.c`, `Src/CPU/PowerPC/Jit/`: recompiled code goes through kaiHEN's
  staging buffer. Each compiled block, with the older blocks linked to it, is published in one
  request. If publishing ever fails, the interpreter takes over.
- `Src/OSD/Switch/SwitchPlatform.cpp`: own SD card folder, output logged to files, and the
  emulator's threads spread over the Switch 2's six cores.
- `Config/Switch2/`, `Src/OSD/SDL/Gui.cpp`: 1280x720 by default, with 1600x900 and 1920x1080
  available, and updated credits.
- `Src/OSD/Switch/LogFiles.cpp`: the three files in `Log/`.
- `Src/OSD/Switch/SwitchAim.cpp`, `AimMath.h`: gyro and Joy-Con mouse aiming, and the gyro's calibration.
- `Src/OSD/Switch/ControllerTab.cpp`, `InGameMenu.cpp`: the Controller tab, and aim options and
  Quit in the pause menu.
- `Src/OSD/Switch/CabinetSetup.h`, `Src/OSD/SDL/Main.cpp`: the automatic cabinet setup. The EEPROM
  layouts, checksums, calibration values and starting contents it uses, and the finding that Star
  Wars Trilogy's upright stick is reversed (`Src/Model3/Model3.cpp`), are the work of the
  Libretro-Supermodel core included in SuperModel NX (`Src/OSD/libretro/`).
- `Src/OSD/Switch/ButtonsTab.cpp`, `GameButtons.cpp`, `PadLayout.h`, `SwitchPads.cpp`: the Buttons
  tab and split Joy-Cons.
- `Src/OSD/Switch/ControllerScreen.cpp`: the controller screen. It replaces the one that SDL opens by
  itself.
- `Src/OSD/Switch/GameSettings.cpp`: the settings in the pause menu.
- `Src/OSD/Switch/Updater.cpp`, `ReleaseInfo.h`, `UpdateScreen.cpp`: the updater. Certificates are
  checked by the console's own TLS service.
- `Src/OSD/Switch/SwitchDisplay.cpp`: the 120 Hz screen.
- `Src/OSD/Switch/DockedBoost.cpp`: the docked boost.
- `Src/OSD/Switch/DynamicScale.h`, `SwitchProfile.cpp`, `Src/Graphics/New3D/`: the resolution that
  drops in heavy scenes, from GPU times that are read without waiting for the graphics driver.
- `Src/OSD/Switch/Themes.cpp`: the looks and colors of the menus.
- `Src/OSD/Switch/MenuPads.cpp`: a single Joy-Con in the game list and the settings.
- `Src/OSD/Switch/RawGyro.cpp`: gyro readings without the system's correction.
- `Src/OSD/Switch/ThreadStacks.c`: more stack for the threads of the graphics driver, and an end for those that it forgets.
- `Src/OSD/Switch/StartAnew.cpp`, `Switch2/program-ld.awk`: back to the game list inside the running program. The linker
  puts the program's own variables in one place, so that they can get the values back that they had at the start.
- `Src/OSD/Switch/Handover.cpp`: the way over the homebrew loader, after an update or if the other one fails. It checks
  that all memory and threads were given back.
- `Src/OSD/Switch/Rows.cpp`: the lines of the settings. `Covers.cpp`: the covers of the game list, read by a thread.
- `Src/OSD/Switch/PlayOptions.cpp`, `Notice.cpp`: the Video tab with the advanced settings, and the message when a game does not
  start.
- `Src/GameLoader.cpp`: ROM files that cannot be read are tried again (every platform).
- `Src/OSD/Logger.cpp`: during a game the log is written by a thread of its own.
- `Src/Model3/TextureUploads.h`: neighbouring texture uploads are joined.
- `Src/OSD/SDL/Crosshair.cpp`: the aim circle. Also, for every platform, crosshairs no longer
  vanish when the screen's DPI is unknown.
- `Src/OSD/Switch/ControlsScreen.cpp`: the screen with the controls. The ROMs are read by a thread of their
  own meanwhile.
- `Src/OSD/Switch/GamePresets.cpp`: the presets for each game.
- `Src/OSD/Switch/CoverNames.cpp`: which game the title of a cover is.
- `Src/OSD/Switch/SideArt.cpp`, `SidePicture.cpp`: the artwork beside the game, and the designs for it.
- `Src/OSD/Switch/GameShare.cpp`, `GuestConsole.cpp`, `GuestScreen.cpp`, `GpuSession.cpp`, `GuestCopy.cpp`, `CabinetLink.cpp`, `SoundPace.h`: the second
  cabinet for another console. `Makefile.switch2` puts the emulator into the program a second time for it, and
  `Src/Network/SimNetBoard.cpp` talks to the other cabinet inside the program instead of over TCP.
