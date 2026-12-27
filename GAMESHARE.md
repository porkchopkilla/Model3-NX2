# GameShare: two Switches, two linked cabinets

Racing games of the Model 3 were built to be linked: two cabinets side by side, one race. With this option your
Switch 2 runs **both** cabinets. You play on the first one. The second one's picture and sound go to another Switch
over the system's own GameShare, and that player's controls come back the same way.

- Each player has a screen of their own.
- The other console needs **no homebrew, no ROMs and no Model3NX2**.
- Both pictures are 1280x720. The 3D of the second cabinet is drawn at 50% of that. It has the same artwork beside the
  game as yours.
- When you play alone, your own settings and the presets for each game count as always.

> [!WARNING]
> **Nintendo can ban either console for this, the second one too.** GameShare from homebrew is not something Nintendo
> allows. The second console may be at the greater risk if it is **not modded**: it is a normal, up-to-date console that
> stays in touch with Nintendo under someone's real account. A banned console loses Nintendo's online services. Only join
> with a console whose owner knows this and accepts it.

**Tested with** a Switch 2 on 23.0.1 with kaiHEN as console 1, started from *Orbitals*, and a retail Switch 2 on 23.6.0,
not modded, as console 2. Other system versions have not been tried.

> It runs two Model 3 machines at once, so do not expect 60 FPS everywhere. The speeds below are from handheld mode; the
> dock has not been tried yet. If something goes wrong, `Log/Supermodel.log` and `Log/System.log` say where.

## Games

| Game | Linked on two consoles | FPS on average, 0.9.4 |
| --- | --- | --- |
| Sega Rally 2 | yes | 60 |
| Scud Race | yes | 57 |
| Virtual-On: Oratorio Tangram | yes | 56 |
| Ski Champ | yes | 55 |
| Daytona USA 2, Power Edition | yes | 54 |
| Harley-Davidson & L.A. Riders | yes | 54 |
| Dirt Devils | yes | 53 |
| Le Mans 24 | yes | 48 |
| Spikeout | yes | 45 to 60 (0.9.1) |
| Daytona USA 2: Battle on the Edge, Scud Race Plus, Spikeout: Final Edition | should work, not tried yet | |

These were measured in handheld mode with this console's picture at 720p to 900p. Since 1.0.0 it is 720p in all linked
games, which should help the ones that had 900p. There are no new measurements yet.

All other games start as always, whatever the option says.

## What you need

**Console 1**, the one with homebrew: a Switch 2 with kaiHEN and Model3NX2.

**A game that has GameShare itself**, on console 1. The system only lets a program share if the game it was started from
may share. Three that other homebrew has used this way:

- *Donkey Kong Bananza*
- *Hyrule Warriors: Age of Imprisonment*
- *Super Mario Party Jamboree – Nintendo Switch 2 Edition + Jamboree TV*

*Orbitals* works with Model3NX2.

**Console 2**: another Switch 2, in the same room. A first Switch can join GameShare as well, but nobody has tried it with
Model3NX2.

**Before you start:**

- **Never accept a system update on console 1.** GameShare may offer one. Decline it: an update can take kaiHEN away.
- Console 2 may be up to date. If it says that console 1 is too old for it, the two cannot be used together.
- Tell the owner of console 2 about the ban risk above.
- Start from a game that really has GameShare. From one that does not have it, the risk is higher.

## Once: turn it on

1. Start Model3NX2 and press **+** for the settings.
2. In the **General** tab turn on **GameShare in linked cabinet games**.
3. In the dock: **Video** tab, **Faster clocks in the dock**: **High**. Two cabinets are twice the work.
4. Press **+** to go back.

## Each time

| | Console 1 (Model3NX2) | Console 2 |
| --- | --- | --- |
| 1 | Hold **R** and start the game that has GameShare, such as *Orbitals*. Keep **R** held until the homebrew menu opens. (After the console was switched on, the first start only gets kaiHEN going: start the game with **R** once more.) | |
| 2 | Start **Model3NX2** and choose a game from the table above. | |
| 3 | Choose your controller, as always. Then comes the screen *GameShare: two consoles, two linked cabinets*. | |
| 4 | | **HOME Menu**, **GameShare**, **Join GameShare**, **A Local User**, and choose who plays. It looks for consoles. |
| 5 | Press **A**: *Look for the other console*. The system's own GameShare screen opens. If it asks who you are, choose your user. | |
| 6 | | Choose console 1 as soon as it is in the list, then **Join GameShare**. |
| 7 | When the other player is listed, start. | |
| 8 | The game loads, twice. | Shows the buttons of the game meanwhile. |
| 9 | The game counts down from five and starts on both. | |
| 10 | *The two cabinets are linked* appears. | |
| 11 | Insert a coin (**−**) and press start (**+**). | The same: **−**, then **+**. |

Start within a few seconds of each other. In the game, both choose the same course, or wait for the other player,
as the machine tells you.

On a single Joy-Con other buttons insert the coin and start. Both consoles show them while the game loads.

## While you play

- **Pause menu**: only on console 1 (**−** and **+** together). It pauses both cabinets; the picture on console 2 gets
  dark meanwhile.
- **Settings in the pause menu** are those of cabinet 1. Only **Artwork beside the game** counts for both screens. Whether
  the picture is 4:3, with artwork, or widescreen is settled for cabinet 2 when the game starts.
- **Saving and loading states** is off with two cabinets.
- **If the other player leaves**, cabinet 2 goes on without a driver. To play together again, choose **Exit** in the pause
  menu and start the game anew.
- **To stop**: **Exit** in the pause menu. Console 2 goes back to its own menu, and yours to the game list.

**B** on the GameShare screen plays alone this time. To never be asked, turn the option off.

The link setting in the test menu of the games is set for you, on both cabinets. The second one gets a copy of
your settings (`NVRAM/GameShare/`), new each time; records made there are not kept. When you play alone again, your
cabinet is by itself again, too.

## If it does not work

| What happens | What to do |
| --- | --- |
| No GameShare screen after you choose a game | Is the option on, and the game in the table? *This build was made with a libounce that is too old*: update the Switch 2 devkit, then build again. |
| *GameShare did not start: …* with a number | Start Model3NX2 from a game that has GameShare, with **R** held. The text says at which step it stopped, `Log/Supermodel.log` says more. |
| Console 2 does not find console 1 | Console 1 must show the system's GameShare screen at that moment. Go closer. Is airplane mode off on both? |
| Console 2 stays black, or keeps showing the buttons | Wait half a minute the first time: the graphics driver compiles its shaders for the second cabinet, too. After that, `Log/Supermodel.log` tells how many pictures reached it, and whether they were black. |
| *The two cabinets are linked* never comes | Some games look for the other cabinet for up to a minute after they start. If it does not come: `Log/Supermodel.log`. |
| It runs slowly on both | The two wait for each other in every frame, so the slower one sets the pace. In the dock turn the faster clocks to **High**. Your picture is 720p already, with supersampling off. |
| It does not come back to the game list | Close the program from the HOME Menu (**X**) and start it again. There is a file `Log/loader.txt` then, and the homebrew loader does it from then on. `Log/Problem.log` says what is known. |

`Log/Supermodel.log` has lines that begin with `GameShare:`, `Other console:` and `[Cabinet 2]`. They tell the speed of
both cabinets, how long they waited for each other, and how many pictures reached console 2.

## How it works

Supermodel can only run one machine at a time, because most of its state is in global variables. So the program
contains the emulator twice (`Src/OSD/Switch/GuestCopy.h`). The second copy draws without a window, and what it has
drawn goes to the display that the system streams to the other console (`GuestScreen.h`, `GuestConsole.h`). The two network
boards are linked inside the program (`CabinetLink.h`): no Wi-Fi is used for that, so the link cannot lag. The
simulation of the network board is Supermodel's own (`Src/Network/SimNetBoard.cpp`).

This builds on work of others: the GameShare part of [libounce](https://github.com/ouncebrew/libounce), and
[PPSSPP for Switch 2](https://github.com/XITRIX/ppsspp-nx2), which showed that two copies of an emulator can share one
program, one graphics driver and a GameShare session.
