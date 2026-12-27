# Changelog

The versions before 1.0.0 were test versions and have not been published.

## 1.0.0

The first public version.

- After a game the program goes back to the game list by itself, with the same window and graphics driver. The homebrew
  loader now and then did not bring it back after several games.
- GameShare: this console's picture is 720p in linked games, too. When you play alone, your settings and the presets count
  as always.
- The settings have a new look, with a line for each of them. The Core tab is gone: its one setting is among the advanced
  ones. The game list has small covers and the kind of game, and starts on the game that was played last. The pause menu has
  the title of the game.
- A new icon and logo. In the game list MODEL and NX2 have the accent color, and the 3 changes with the look.
- The Lost World always shows the aim circle, and the other games their own. There is no setting for it any more.
- The log is written by a thread that ends as it should. 0.9.3 took it for one of the graphics driver.
- `Supermodel.log` goes on with the second game of a run. In the first builds of 1.0.0 it stopped after the first one.

## 0.9.4

GameShare: the artwork beside the game is on the other console's screen, too, with your bezels and your
setting for it. Only the game itself is copied for that screen in every frame now, not what is beside it: 28% less.

## 0.9.3

After GameShare the program goes back to the game list again. 0.9.2 found that one thread, probably of the
graphics driver, still waits for something then, and closed the program for that. Now that thread is ended and its
memory given back. `System.log` says which one it was.

## 0.9.2

The crash on the way back to the game list after GameShare. The program now waits until the system has given
back what the second cabinet used, and puts right what it can. If something still stays behind, it closes to the HOME
Menu, with a message at the next start, instead of crashing. `System.log` says what it was, and `Problem.log` has a
part if the game list did not come back.
Sound chip, every platform: a game that writes behind the chip's sound stack (0x680 to 0x6FF) or its registers no
longer overwrites the emulator's own pointers. `GAMESHARE.md` and two license files were missing in the package.

## 0.9.1

GameShare: the program no longer ends when the two cabinets find each other (a setting that only Windows had).
The other console gets as much sound as it plays; it was ten times as much, which cost time as well.

## 0.9.0

GameShare for the linked cabinet games. Your Switch 2 runs a second cabinet at 1280x720 with the 3D at 50%,
and another Switch shows it and plays it. It is an option in the General tab, off at first. GAMESHARE.md is the
tutorial.

## 0.8.2

Turning far away from the screen no longer moves the middle. What went further than 45 degrees past an edge
was forgotten, so that the aim was off by as much when you came back, and an arm hanging down did the same. The aim now
follows from how the controller is held in the room.

## 0.8.1

Handsome_van's bezel set for Model 3 works as it comes: its names are understood, also in a folder of its own
in `Bezels/`, and its art keeps its full height.

## 0.8.0

Covers from romM2NX get the names the game list looks for, by themselves. Artwork beside the game in place
of the black bars: your own bezels, the cover, or an arcade design for each kind of game. The gyro: one bad shot at the
target changes less, a Joy-Con that wanders a lot is corrected from its first shots on, and one that was
spun around once is no longer taken for a player who has moved.

## 0.7.0

The gyro drifts less. What it learns from the target now uses all the shots of a game together, so that a
bad shot does not spoil it, and centering with a button no longer teaches it anything wrong. Slow movements count
in full, and a Joy-Con on a table stands completely still. *Calibrate the gyro* is in the pause menu's Controls
settings now, as it is hardly needed any more. When a game ends in the middle, `Problem.log` says how far it got.

## 0.6.1

The target says what to do: point the Joy-Con at it like a TV remote and shoot. It stays for ten seconds
or until every player with a gyro has shot, and P1 READY and P2 READY turn green. It does not come for players who aim
with the mouse.

## 0.6.0

A target to shoot at when a game starts, after the pause menu and after HOME, which lines up the
gyro. The program learns from it how much the gyro wanders in your hand, and corrects that. Our aim circle is
hidden in L.A. Machineguns and The Ocean Hunter, which draw their own, and that one can be matched to where you point.

## 0.5.2

On the screen with the controls, texts no longer run into each other or off the screen: what is too
long gets smaller, and the line at the bottom makes room. Racing games say there that a single sideways Joy-Con is
enough.

## 0.5.1

A picture that suits each game, and gyro aiming in gun games with the stick everywhere else, without
setting anything up. Each has a switch. The aim is centered when the game begins, and after
calibrating you point at the middle; before, the way the Joy-Con happened to be turned while the game was loading,
or how it lay on the table, became the middle. Calibrating is steadier on soft surfaces. The screen with
the controls says **separate** or **pair** in bold and tells about mouse aiming. **Removed**: faster graphics in
handheld, which made games slower.

## 0.5.0

The controls of each game on the whole screen while it loads, with a countdown when it is ready, and
in the pause menu. A single Joy-Con held sideways for one or two players in Virtua Fighter 3, Fighting Vipers 2,
Virtua Striker 2 and Magical Truck Adventure, and presets for every other game. Calibrating the gyro takes five
seconds instead of three and is more exact; the zero point gets better while a controller lies
still, follows slow changes, and is kept.

## 0.4.9

The aim no longer corrects too much. The system finds a new zero point each time a controller lies
still, and the calibration was added on top of that. **Calibrate once more**: earlier calibrations are not used.
A shorter pause menu. The refresh rate next to the frame rate, an advanced setting. A single Joy-Con works in
the game list and the settings, with its stick and with a pointer. **B** goes back from the settings.

## 0.4.8

The aim no longer turns to one side by itself. When a controller lies still the system reports a
turning speed of exactly 0; 0.4.7 took that for the zero point and threw the calibration away. Calibrating
takes three seconds now. **L** and **R** go through the tabs of the settings, a **Themes** tab with the looks
and colors of romM2NX, and a first round of polish for the game list, the settings and the pause menu.
In the Controller tab a stick click centers the aim. After backing out of the controller screen the game
waits until the program is in front again, and `Problem.log` says how far the first frames got.

## 0.4.7

The gyro no longer drifts and snaps back after a while. The system corrects the gyro by itself
and can take slow, steady aiming for a drifting sensor; with a calibrated controller that is now kept to
the least the system allows. **Calibrate once more**: earlier calibrations were measured on top of that
correction. A message says so when a game starts. Each game in `Supermodel.log` begins with its date.

## 0.4.6

A loose Joy-Con points like a Wii Remote: flat and towards the screen is the middle, from the
start and after calibrating, which takes one step now. Before, the height it was held at when the game
or the gyro started became the middle. Three log files that go on, instead of a new one for every game.

## 0.4.5

The gyro follows the direction the controller points in. Twisting the wrist, slow movements
and pointing far past an edge no longer move the center, and up and down cannot wander off. Calibrate
the gyro in the pause menu or the Controller tab, for each kind of controller, and a sensitivity of its
own for handheld mode. The log says how far off the aim was each time it is centered.

## 0.4.4

Backing out of the controller screen brings it back until a controller is chosen. SDL no
longer opens a second controller screen in the middle of a game's first frame, which is where games
crashed after backing out. Settings in the pause menu: video, speed, controls, buttons and sound. The
pause menu is as large at 1080p as at 720p. Fixed: the log always said 0 driver threads.

## 0.4.3

The graphics driver's threads get 1 MB of stack instead of 128 KB, and the recompiler gets its
memory before the game starts, both against crashes in the first frame. Freezes and crashes of the
driver are in `Log/Problem_1.log` too. *Check games* (R in the game list) reads every zip and says what
is wrong with it, also in `Log/roms.txt`. The 3D resolution goes below the chosen limit for a moment
rather than stutter. New option: the graphics chip in handheld mode as fast as in the dock. The pause
menu shows the screen's refresh rate.

## 0.4.2

Memory lent to the system for the network and the sound is not used again before the system
has let go of it, which could crash a game while it was starting. A crash or a failed start leaves
`Log/Problem_1.log`. A game that does not load says which files are damaged or missing, and a damaged
one no longer starts. Turning the 120 Hz screen off works. The docked boost watches the chip's own
temperature sensors.

## 0.4.1

120 Hz screen with VRR in handheld mode, faster clocks in the dock, 3D resolution that
drops for a moment in heavy scenes. All the emulator's settings, with plain names and explanations,
under *Advanced settings* in the Video tab; VSync can be on only in the dock. Measuring the graphics chip no longer holds a frame up. ROM files
are read again if the SD card fails, and a game that does not start says why.

## 0.4.0

Controller screen before each game and in the pause menu, pause menu for one Joy-Con with a
gyro or mouse pointer, updater. Fixed: every game stood still for a moment every 5 seconds while the
log was written. Fewer texture uploads against stutter in L.A. Machineguns.

## 0.3.0

Automatic cabinet setup (Daytona USA 2, Scud Race, Star Wars Trilogy, L.A. Machineguns
and others), Buttons tab for shooting and driving games, one pair of Joy-Cons split between two
players.

## 0.2.0

Gyro and Joy-Con mouse aiming, aim circle, Controller tab, − quits from the game
list, Quit in the pause menu. Fixed: player 2's guns had no controls, crosshairs were invisible.

## 0.1.0

First Switch 2 build.
