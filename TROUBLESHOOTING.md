# Troubleshooting

[Aiming](#aiming) · [Games](#games) · [Speed](#speed) · [GameShare](#gameshare) · [Report a problem](#report-a-problem)

The pause menu is **−** and **+** together. On a single Joy-Con, hold **−** or **+** for a second.

## Aiming

### The aim is off center

- **Handheld**: hold the console the way you play and press **L** or **R**.
- **Pair of Joy-Cons or Pro Controller**: point at the middle of the screen and press **L** or **R**.
- **Single Joy-Con**: point at the middle of the screen and click the stick.

### The aim drifts to one side

Calibrate the gyro:

1. Pause menu > **Settings** > **Controls** > **Calibrate the gyro**.
2. Lay the Joy-Con flat on a table, **ZL**/**ZR** side facing the screen. In handheld, lay the whole console down. Let go for five seconds.
3. Pick it up, point at the middle of the screen and press **A** or the trigger. In handheld, just hold it the way you play.

It's saved for each controller.

### The game's circle isn't where you point

L.A. Machineguns, The Ocean Hunter, Gunblade NY, Rail Chase 2 and Behind Enemy Lines draw their own circle. It's lined up already, but if it feels weird in your game, match it yourself:

1. [Center the aim](#the-aim-is-off-center) first.
2. While playing, pause menu > **Settings** > **Controls** > **Match the game's own circle**.
3. The game's circle stops in one spot. Put the red circle on it and shoot.
4. Do the same for the second spot.

With two players, both do it at the same time. Player 2 has the green circle.

Made it worse? **Forget the match** in the same menu goes back to the built-in setting.

### Player 2 doesn't get a target or can't aim

Pause menu > **Settings** > **Controls**, set **Player 2 aims with** to gyro.

### The gyro goes the wrong way

Turn on **Reverse gyro left/right** or **Reverse gyro up/down** in the same menu.

## Games

### A game doesn't start

Press **R** in the game list. It checks your ROMs and tells you what's missing. Some versions need the zip of the main game too (`dirtdvlsj` needs `dirtdvls`).

Also make sure you opened the homebrew menu by holding **R** while starting a game. The emulator needs the full memory.

### The controls are weird in one game

Turn **Best controls for each game** back on in the **Controller** tab. To change single buttons, use the **Buttons** tab.

### No rumble

Check **Rumble** in the **Controller** tab and *Controller Vibration* in the console's settings.

Over Rev also needs a change in its test menu. Click the right stick, go to *Foundational Setting* and set *HARDWARE TYPE* to *SEGA STCC*.

### It doesn't come back to the game list

Close it from the HOME Menu and start it again.

## Speed

### Stutter in the first minutes

Normal. Shaders are being built, and they're saved for next time.

### Games feel slightly too fast

They run at 60 FPS, the arcade ran at 57.5. Change **Game speed** in pause menu > **Settings** > **Screen and speed**.

### A game runs slow

Turn **Best picture for each game** back on in the **Video** tab. In the dock you can also turn on **Faster clocks in the dock**.

## GameShare

| Problem | Fix |
| --- | --- |
| Wireless is off (2203-0023) | Turn Airplane Mode off on both consoles, then **Try again** |
| GameShare doesn't start | Open the homebrew menu from a game that has GameShare |
| Console 2 can't find console 1 | Console 1 has to be on the GameShare screen. Move closer |
| Console 2 stays black | Wait half a minute, shaders are being built |
| The cabinets don't link | Give it a minute, some games are slow to find each other |
| *NETWORK ERROR* in a Model 2 game | Wait a minute. Still there? Delete `NVRAM/GameShare/<game>-1.nv` and `-2.nv` and restart the game |
| It's slow on both | Dock console 1 and set **Faster clocks in the dock** to **High** |

Setup steps are in [GAMESHARE.md](GAMESHARE.md).

## Report a problem

Open an [issue](https://github.com/porkchopkilla/Model3-NX2/issues) with the game, what happened, and these files from `/switch/model3nx2/Log/`:

- `Problem.log`
- `System.log`
- `Supermodel.log`
