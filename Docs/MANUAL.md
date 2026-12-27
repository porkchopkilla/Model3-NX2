# Model3NX2: manual

Everything the [README](../README.md) leaves out: each menu, every button and setting. Two consoles have a
[guide of their own](../GAMESHARE.md).

- [Covers](#covers)
- [Artwork beside the game](#artwork-beside-the-game)
- [Menus and themes](#menus-and-themes)
- [Choosing controllers](#choosing-controllers)
- [The controls on the screen](#the-controls-on-the-screen)
- [Presets for each game](#presets-for-each-game)
- [Pause menu](#pause-menu)
- [Gun games: gyro, mouse and aim circle](#gun-games-gyro-mouse-and-aim-circle)
- [Buttons](#buttons)
- [Two players](#two-players)
- [Cabinet setup](#cabinet-setup)
- [Even play and advanced settings](#even-play-and-advanced-settings)
- [Updates](#updates)
- [Quitting](#quitting)
- [If something goes wrong](#if-something-goes-wrong)

## Covers

The game list looks for a cover with the name of the ROM set: `Covers/dirtdvls.png`. romM2NX puts covers there with
the title of the game: `Dirt Devils.png`. When the game list opens, Model3NX2 finds out which game such a title is and
renames the picture. **Rename covers from romM2NX** in the **General** tab turns this off, and says what it did.

- Titles may differ a little: *Daytona 2 - Power Edition*, *LA Machine Guns*, *The Lost World - Jurassic Park*.
- Versions of a game with the same title share one cover, that of the main set.
- A new cover takes the place of the old one, which is moved to `Covers/Replaced`.
- A picture that fits no game, or more than one, is left alone. `System.log` has a list.
- PNG and JPEG can be shown. WebP cannot, and keeps its name.

## Artwork beside the game

The machines had a 4:3 screen, which leaves a black bar on each side of the Switch's. **Artwork beside the game**
(Video tab; also on the Video page of the pause menu) fills them:

| | |
| --- | --- |
| Automatic | your own picture for the game from `Bezels/`; if there is none, the whole cover; if there is none, an arcade design |
| Whole cover | the cover on each side, with its own colors out of focus behind it |
| Cover, filled | the cover as high as the screen, its left part on the left and its right part on the right |
| Arcade design | a design that suits the kind of game: stripes for racing, a target for gun games and so on |
| Off (black) | as before |

Nothing is ever drawn over the game. In widescreen, or stretched to 16:9, there are no bars, and no artwork.
With GameShare the other console shows the same artwork beside cabinet 2. It needs no files for that.

**A set of bezels for every game** is the
[SEGA Full Model 3 Bezel Set](https://forums.launchbox-app.com/files/file/4707-sega-full-model-3-bezel-set/) by
**handsome_van** on the LaunchBox forum (free account). Copy its pictures into `sdmc:/switch/model3nx2/Bezels/`, or the
whole folder they come in. They need no new names. The set is not part of Model3NX2: it is handsome_van's work, with
artwork that belongs to the makers of the games.

**Your own pictures** go there too, as PNG or JPEG. The name is that of the ROM set (`scud.png`), the title of the game
(`Scud Race.png`) or a common short form (`VF3TB.png`, `Daytona 2 PE.png`). A version of a game without a picture of its
own takes that of its main version. `default.png` is for all games without one. Bezels for 16:9 screens fit, as they are
made for other emulators, with a transparent or black hole in the middle: the edges of the hole are laid on the edges of
the game, whatever size it was made for. A picture without a hole lies behind the game like a poster. The arcade designs
are drawn by the program and contain no artwork of the games.

## Menus and themes

The game list shows a small cover for each game, what kind of game it is, and more about the selected one on the right:
whether it is aimed with the gyro, has two players, or can be linked over GameShare. The covers appear one after the
other and never hold up the list. The cursor starts on the game that was played last.

**+** in the game list opens the settings. **L** and **R** go from tab to tab, and **+** goes back. Every setting is a
line of its own: **A** turns a switch, opens a list, or takes hold of a slider, which left and right then move in steps
of 5.

The **Themes** tab has the nine looks of romM2NX (RomM, Cover Colors, Acrylic, Brutal, Midnight, Daylight,
Synthwave, Terminal, Pocket) and its accent colors. Any look goes with any accent; *Match the look*
is the color it was made with. Cover Colors takes its colors from the cover of the selected game. The logo at
the top of the game list goes with both: MODEL and NX2 have the accent color, and the 3 changes with the look. The pause
menu uses the same colors. The text is in the console's own font.

With a **single Joy-Con**, held upright, the menus work as the pause menu does. The stick moves the cursor. A
pointer follows the gyro; it takes over when you move it, and the stick takes over again when you use that.

| | Left Joy-Con | Right Joy-Con |
| --- | --- | --- |
| Choose | Right, ZL (pointer) | A, ZR (pointer) |
| Back | Down | B |
| Settings | − | + |
| Other tab | L, SL, SR | R, SL, SR |
| Center the pointer | press the stick | press the stick |

A list scrolls while the pointer is at its upper or lower edge. The words in the bar at the bottom can be
pointed at, too.

## Choosing controllers

The console's controller screen opens before each game, for one or two players depending on the game.
Hold a Joy-Con sideways and press **SL** and **SR** to use it alone. If you back out with **B**, the
screen comes back until a controller is chosen.

To play a two-player game alone with the Joy-Cons attached to the console, press **B** once: the next
screen is for one player and accepts them.

**Change controllers** in the pause menu opens the same screen during a game. It also opens when every
controller has been gone for 3 seconds. To start games without it, turn off **Ask for controllers** in the
Controller tab.

## The controls on the screen

From the moment you choose a game until it runs, the whole screen shows two Joy-Cons with a line to every
button the game uses and what it does, and which controller the game is meant for. When the game is ready, it
says so and counts down from five. **A** (**Right** on a left Joy-Con) starts it at once.

For gun games there is a box at the foot: how to center the aim, and where to switch to aiming with the
Joy-Con as a mouse. With the gyro it counts down from ten, and there is a target in the middle of the screen: point the
Joy-Con at it like a TV remote and shoot, and the game begins with the aim centered there. If the time runs out, the direction it points in just then is the middle, at the
height you usually hold it.

Racing games have one, too: a single Joy-Con held sideways is enough for them. Press **SL** and **SR** on it in the
controller screen, or later with **Change controllers** in the pause menu.

**Show the controls** in the pause menu brings the same screen back. It is drawn from your settings, so it is
right for buttons you have changed. Once the controllers are chosen it shows the layout for yours.

| Meant for | Games |
| --- | --- |
| **Separate** Joy-Cons, upright, one per player | The Lost World, L.A. Machineguns, The Ocean Hunter, Star Wars Trilogy |
| **Separate** Joy-Cons held sideways, one per player | Virtua Fighter 3, Fighting Vipers 2, Virtua Striker 2, Magical Truck Adventure |
| A **pair** or a Pro Controller | the driving games, Spikeout, Virtual-On, Bass Fishing, Ski Champ |

Every game can be played with any of the three. To start games without this screen, turn off **Show the
controls while it loads** in the Controller tab.

## Presets for each game

Two switches, both on by default. They only change the running game; your own settings stay as they are and
are used when a switch is off.

- **Best picture for each game** (Video tab; also on the Video page of the pause menu) chooses the resolution,
  supersampling, render scale and how far the 3D resolution may drop. Widescreen stays your choice, and takes
  one size off.

  | | Handheld | Dock |
  | --- | --- | --- |
  | The Lost World | 1920x1080 | 1920x1080 |
  | Virtua Fighter 3, Scud Race, Dirt Devils, Bass Fishing | 1600x900 | 1920x1080 |
  | L.A. Machineguns, Star Wars Trilogy, Daytona USA 2 | 1280x720 | 1600x900 |

  These come from logs in handheld mode. The other games are not measured yet: those of the later boards
  (Step 2.x) are treated like the last line, the rest like the second. Nor are the sizes for the dock.
- **Best controls for each game** (Controller tab; also on the Controls page of the pause menu): gun games are
  aimed with the gyro, or with what you choose for them there. All other games use the stick, and their pause
  menu has no pointer.

A section for a single game in `Config/Supermodel.ini` still has the last word.

## Pause menu

Press **−** and **+** together. With one Joy-Con, hold its **−** or **+** for a second, or use its
Pause menu button in shooting games.

| | Pair or Pro Controller | Left Joy-Con alone | Right Joy-Con alone |
| --- | --- | --- | --- |
| Choose | A | Right | A |
| Back to the game | B | Down | B |
| Move | D-pad, stick | stick | stick |

If a player aims with the gyro or the mouse, a pointer appears, in every game. **ZL** or **ZR**, or the
mouse button, chooses what it points at, and a stick click centers the gyro. In games without a gun that needs
**Best controls for each game** turned off. When the menu closes the
buttons belong to the game again.

The menu says which game is paused, and has only what is needed while playing. On **Save state** and **Load state**, left and right choose the
slot. Who aims with what and splitting the Joy-Cons are under **Settings**, **Controls**. For games
without a gun, **Menu pointer** is there: the same setting as player 1's aim.

### Settings during a game

**Settings** in the pause menu has five pages; **L** and **R** go from one to the next. Left and right
change a value. What you change is used at once and kept for the next time.

- **Video**: resolution, widescreen, supersampling and the rest of the picture. The picture is rebuilt
  when you stop at a value, which takes a moment.
- **Screen and speed**: 120 Hz, faster clocks, VSync, speed limiter, game speed.
- **Controls**: aiming, sensitivity, split Joy-Cons.
- **Buttons**: choose an action, then press the button for it. It becomes the only one for that action.
  The Buttons tab in the game list can give an action two buttons.
- **Sound**: volumes.

The 3D engine, the recompiler and the processor settings only work from the start of a game. They are
in the Video tab of the game list.

## Gun games: gyro, mouse and aim circle

Set these in the **Controller** tab of the settings (**+** in the game list), which has a box to
try them in, or during a game in the pause menu (**−** and **+** together).

| Aim with | How |
| --- | --- |
| Left stick | As in SuperModel NX |
| Gyro | Point the controller. If one player has both Joy-Cons, the right one aims. **L** or **R** centers the aim |
| Joy-Con mouse | Slide a loose Joy-Con 2 on its edge. **R** or **ZR** fires (**L** on the left one) |

- Players 1 and 2 choose separately. Works in The Lost World, L.A. Machineguns and The Ocean
  Hunter, and for player 1's flight stick in Star Wars Trilogy.
- Until the gyro or mouse reports movement, the stick keeps working.
- **ZR** or **A** fires, **ZL** or **B** is the second trigger. In The Lost World, aiming at the
  edge of the picture reloads.
- The **aim circle** follows whichever of the three you use: red for player 1, green for player 2. It is there in
  The Lost World, which shows nothing by itself.
- L.A. Machineguns, The Ocean Hunter and Star Wars Trilogy draw a circle of their own, and that is where the shots go.
- If the gyro moves the wrong way, use the two **Reverse** options.

You can turn as far away from the screen as you like: to reload, to rest your arm, or right around. When you come back
the aim is where it was.

### The target

A gyro only feels turning. It cannot know where the screen is, and loses its direction while the game is paused,
and at once when the console sleeps or shows the HOME menu. So a target appears when you leave the pause menu and
when you come back from HOME. Point the Joy-Con itself at it, like a TV remote, and press **ZR** (**ZL** on a left one; **A** and
**L**/**R** work, too). There is no pointer to line up: one would only show where the aim has wandered to. After ten
seconds the game goes on without a shot.

It waits for every player who aims with a gyro. **P1 READY** and **P2 READY** turn green once that player has shot,
and when both are, the game goes on. If only one has, **B** (**Down** on a left Joy-Con) starts without the other. Who
aims with the mouse or the stick has nothing to do there, and if nobody uses a gyro the target does not come.
It does not come if you centered the aim just before. In handheld mode the aim is centered without it.

Every shot at the target also teaches the program. In your hand a gyro reports a little more or less than on a table,
always to the same side. That is what is left of the drift, two to five degrees a minute and with some Joy-Cons more,
and no calibration on a table can find it. How far the gyro says it has turned from one shot to the next gives it away. Nobody points quite
exactly, so all the shots of a game count together: the longer you play the better it gets, and one bad shot is put
right by the next. What was learned is kept, also when you close the game from the HOME menu later on. Centering the aim
with a button in the middle of a game teaches nothing, so do that whenever you like. **Target to line up the aim** in
the pause menu, **Settings**, **Controls** switches the target off.

### Matching a game's own circle

If the circle of L.A. Machineguns or The Ocean Hunter is not where you point, although you have just centered the
aim, choose **Match the game's own circle** in the pause menu, **Settings**, **Controls**, while you are playing. The
game's circle then stands still at two places, one after the other. Lay the red circle on it each time and shoot.
From then on the game's circle goes where you point. The gun does not shoot meanwhile, and the game goes on, so
do it in a quiet moment. **Forget the match** undoes it.

### Calibrating the gyro

A gyro never reports exactly zero when it lies still, and that changes as the controller warms up. The
system has a correction of its own. It can mistake slow, steady aiming for that error, and every time the
controller lies still it finds a slightly different zero, so that a calibration made before is wrong
afterwards. For a calibrated controller the program therefore asks the system for the readings without that
correction, and does it alone. Should the system refuse, there is no correction of ours on top of its own:
laying the controller down for a few seconds then makes the system find a new zero. `Supermodel.log` says which
of the two it is (*corrected by this program alone* or *by the system at rest*).

Every movement counts, however slow. Only when the controller lies on something, as even as no hand can hold it, the
aim stands still. Up and down are corrected by gravity all the time. Left and right cannot be, so without a
calibration the aim slowly wanders to one side.

A new Joy-Con does it on its own: lay it on a table for ten seconds while a game runs. After that the target does the
rest, and there is no need to calibrate again unless the aim suddenly drifts a lot. To do it by hand:

1. Choose **Calibrate the gyro** in the pause menu, **Settings**, **Controls**, or in the **Controller** tab.
2. Lay the Joy-Con flat on a hard table with **ZL** or **ZR** towards the screen, and let go for five seconds.
   On something soft, or that shakes, it takes up to nine. A Pro Controller, or the console in handheld mode:
   the same way.
3. Pick it up, point at the middle of the screen and press **A** or the trigger. In the Controller tab press a
   stick in instead.

A result close to the one before is averaged with it.

A loose Joy-Con points like a Wii Remote: held level and towards the screen, it aims at the middle, however
it was held when the game started. If the screen stands lower than your hand, like the console on its
stand, or higher, point at the middle of it and press **L** or **R**. That lasts until the game ends or
the gyro is calibrated.

It is kept for each kind of controller: the console in handheld mode, a Pro Controller, the left and the
right Joy-Con, and the same for player 2. The right one is used by itself when you change from one to
another. A controller that lies on a table for about six seconds during a game is measured without being
asked, and the longer it lies there the better the result; that is kept, too. **Forget the gyro calibration** is in the pause menu's Controls page.

Handheld mode has its own **Gyro sensitivity, handheld**. If you change how you sit or stand, center the
aim again with **L** or **R** (stick click on a single Joy-Con).

## Buttons

The **Buttons** tab sets the buttons of every game. The games are in nine groups, and each has three layouts
with a preset: a pair of Joy-Cons or a Pro Controller, the left Joy-Con alone, and the right Joy-Con alone.

Press **A** on a box, then the button you want. The same button again takes it off, and waiting
changes nothing. **Use the preset** goes back. The `Input...` lines of `Config/Supermodel.ini` are only used
for what the groups do not cover.

| Shooting games | Pair | Left alone | Right alone |
| --- | --- | --- | --- |
| Shoot | ZR, A | ZL, Right | ZR, A |
| Reload / 2nd trigger | ZL, B | L, Down | R, B |
| Center the aim | L, R | stick click | stick click |
| Start | + | − | + |
| Insert coin | − | Up | X |
| Pause menu | − and + | Left | Y |

| Driving games | Pair | Left alone, sideways | Right alone, sideways |
| --- | --- | --- | --- |
| Accelerate | ZR, A | Down | X |
| Brake | ZL, B | Left | A |
| Gear up / down | R / L | SR, ZL / SL, L | SR, ZR / SL, R |
| Start | + | − | + |
| Insert coin | − | stick click | stick click |

Sideways means with **SL** and **SR** up. The stick is then turned with the Joy-Con.

| Fighting games | Pair | Left alone, sideways | Right alone, sideways |
| --- | --- | --- | --- |
| Move | stick, D-pad | stick | stick |
| Punch | B | Left | A |
| Kick | A | Down | X |
| Guard | Y | Up | B |
| Escape | X | Right | Y |
| Start | + | − | + |
| Insert coin | − | stick click | stick click |

Soccer has the short pass, long pass and shot on the first three of these. The other groups are Spikeout,
Virtual-On, Bass Fishing, Ski Champ and Magical Truck Adventure: the screen with the controls shows them.

## Two players

Two players on one console work in the gun games, Virtua Fighter 3, Fighting Vipers 2, Virtua
Striker 2 and Magical Truck Adventure.

- **Two controllers**: the second one is player 2.
- **Two Joy-Cons, one each**: in the controller screen each player holds one sideways and presses **SL** and
  **SR**. They are two controllers then.
- **One pair of Joy-Cons, split**: in gun games, fighting games, Virtua Striker 2 and Magical Truck Adventure
  choose **Split: one player each** in the Buttons tab, or
  **Joy-Cons: one each** in the pause menu. Each Joy-Con then has its own gyro, mouse, stick and
  buttons. Player 1 has the right one unless you change it. Hold **−** and **+** together for half
  a second for the pause menu.

- **Two consoles, two linked cabinets**: Daytona USA 2, Scud Race, Sega Rally 2,
  Dirt Devils, Le Mans 24, Harley-Davidson, Ski Champ, Spikeout and Virtual-On. Your Switch 2 runs both cabinets, and the
  second player joins from another Switch over GameShare, with a screen of their own. That console needs no homebrew
  and no game. Turn on **GameShare in linked cabinet games** in the General tab. Both pictures are 720p then; when you play alone,
  your own settings count.
  **[GAMESHARE.md](../GAMESHARE.md) explains it step by step.**

Linked cabinets over the internet, or between two consoles that each run Model3NX2, are not supported.

## Cabinet setup

An arcade operator had to set up each cabinet in its test menu. Model3NX2 does the part that stops
games from working, in `NVRAM/<game>.nv`, before a game starts:

- Linked games (Daytona USA 2, Scud Race, Sega Rally 2, Le Mans 24 and others) are set to a single
  cabinet, or to the first and the second one when you play over GameShare. Without that they stop with
  "network board not present".
- The guns of L.A. Machineguns, The Lost World and The Ocean Hunter are calibrated. Without that the
  game ignores the aim.
- Star Wars Trilogy is set to the upright cabinet, as the deluxe one needs a force feedback stick,
  and its stick is calibrated.

Nothing else in the file changes, and your file from before is kept once as `<game>.nv.bak`. To do
all this yourself, turn off **Set up cabinets and guns for me** in the Controller tab.

## Even play and advanced settings

In the **Video** tab:

- **120 Hz screen with VRR (handheld)**, on by default: asks the system for the console's own screen
  at 120 Hz with a variable refresh rate. The games keep their speed; a frame appears the moment it is
  ready. With this on, a game speed of 57.5 FPS, that of the original machines, should look
  even as well. On a TV everything stays at 60 Hz.
- **Lower the 3D resolution in heavy scenes**, down to 50% by default: while the graphics chip takes
  too long, the 3D scene is drawn smaller and enlarged. Text and 2D layers stay sharp. It comes back
  by itself about a second after the scene gets lighter.
- **Faster clocks in the dock**, off by default: asks the system for higher processor and graphics
  clocks while a game runs in the dock. *High* goes up to 1.7 GHz and 1.4 GHz, *Medium* halfway, and
  never above what the system itself offers. The console gets warmer and louder. Above 80 °C the
  system's clocks return until the chip is at 70 °C. They also return when the console leaves the
  dock or the game ends. If the program crashes, they return at the next change of dock, sleep or
  restart. Do not use it together with ovrclock's own profile for the same title. A few seconds after raising
  them the program measures how fast the processor really is, and goes back if it got slower.
  There is no such setting for handheld mode any more: a faster graphics chip there made the processor
  half as fast, and Star Wars Trilogy ran at 40 to 50 FPS instead of 60.

**Advanced settings**, the switch at the bottom of the tab, shows all the other settings of the emulator below it:
screen and speed, picture, crosshairs, 3D engine, emulation (with the speed of the emulated processor) and log. The text
under the list explains the setting under the cursor, and the last line of it puts them all back. The Audio tab shows
more then, too.

- **VSync** can be off, always on, or on *only in the dock*, since the 120 Hz VRR screen does not need
  it. With the speed limiter off, the TV sets the speed in the dock and the limiter still
  works in handheld mode.
- **Game speed** is 60 or 57.5 FPS. The two lines below it say what the choices come to, handheld and
  on a TV.
- **Show the screen's refresh rate during a game**, off by default: `120Hz VRR` or `60Hz` in the top left
  corner, as the screen itself reports it, next to the frame rate if that is shown. It is also in the pause
  menu, under **Settings**, **Screen and speed**.
- Left out because they do nothing on this console: full screen and window settings, the choice of input
  system, cabinet outputs, force feedback and the network board.

`Log/Supermodel.log` says every 5 seconds what the screen, the clocks and the resolution do.

## Updates

Model3NX2 looks for a new version when the game list opens. If there is one, it asks once, and
**(Y) Update** stays above the list. The new version is downloaded from this repository's
[releases](https://github.com/porkchopkilla/Model3-NX2/releases), checked, and put in the place of the
`.nro` that is running, wherever it is on the SD card. Settings, ROMs, saves and NVRAM are not
touched. `Games.xml` and `Music.xml` are renewed unless you changed them.

The **General** tab can check now, and has a switch to turn the automatic check off. Nothing
is sent but the request itself, and the network is never used during a game.

NVRAM, covers, controls and every setting work as in SuperModel NX, with `model3nx2` in place of
`supermodel` in the paths: see the [original README](SuperModel-NX-README.md).

## Quitting

**−** in the game list closes the program (this can be turned off in the Controller tab). During a
game **−** is the coin button, so go back to the game list first (**Exit to the game list** in the pause menu).

## If something goes wrong

If a game does not start, the game list comes back with the reason. A file that cannot be read from
the SD card is tried four times first.

Look in `sdmc:/switch/model3nx2/Log/`:

There are three, and each goes on from one game to the next. Every part begins with a line of equals signs,
the date and the version. A file over 4 MB loses its oldest part.

- `Problem.log`: only crashes and games that did not start or did not end as they should, with the last lines of the
  other two. A game that is closed from the HOME menu leaves a few lines there as well: from here it looks like a crash.
  `state.txt` and `crash.txt` are its parts, for a moment.
- `Supermodel.log`: every game that was played. It names the OpenGL version, says whether the recompiler
  started (`PowerPC recompiler enabled (kaiHEN staged...)`) and logs frame rate and timings
  every 5 seconds. `Slow frames` lists the worst frames since then and where their time went.
- `System.log`: everything from before a game starts, the updater, and what the graphics driver says.
  Look here if the game list never appears.

After a game the program goes back to the game list by itself. If that ever fails, there is a file `loader.txt` in the
same folder afterwards, and the homebrew loader does it from then on, as before 1.0.0. Delete the file to try the new way
again.

If a game misbehaves, try `PowerPCJit = 0` and `JitNativeFP = 0` one at a time in that game's own
section of `Config/Supermodel.ini` and report which one helped.
