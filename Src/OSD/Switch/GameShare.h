/**
 ** Supermodel
 ** A Sega Model 3 Arcade Emulator.
 **
 ** This file is part of Supermodel.
 **
 ** Supermodel is free software: you can redistribute it and/or modify it under
 ** the terms of the GNU General Public License as published by the Free
 ** Software Foundation, either version 3 of the License, or (at your option)
 ** any later version.
 **/

/*
 * GameShare.h
 *
 * Model3NX2 (December 2026): two linked cabinets, one for each of two consoles.
 *
 * This console runs both. The second cabinet is a second copy of the emulator
 * in this program (GuestCopy.h) at 1280x720 with the 3D at half of that. Its
 * picture and sound go to the other console over the system's GameShare
 * (GuestConsole.h), and the other player's controls come back the same way.
 * The two cabinets are linked inside the program (CabinetLink.h). The other
 * console needs neither homebrew nor the game.
 *
 * Main thread only, except where noted. Main.cpp calls these in the order they
 * stand here. Stop() can be called at any time, and more than once.
 */

#ifndef INCLUDED_GAMESHARE_H
#define INCLUDED_GAMESHARE_H

#ifdef __SWITCH2__

#include "Util/NewConfig.h"
#include <string>

struct Game;
struct SDL_Window;
class IEmulator;
class ROMSet;

namespace GameShare
{
  extern const char *const kSetting;          // in Supermodel.ini
  void AddSettings(Util::Config::Node *config);
  void DrawSetting(Util::Config::Node &config);       // in the General tab

  // Cabinets of this game could be linked in the arcade, and can be here
  bool CanLink(const Game &game);
  bool Wanted(const Util::Config::Node &config, const Game &game);

  // Memory for the second recompiler, before anything else of the game runs
  // (Model 2 has none, but is prepared all the same)
  void Prepare(const Game &game);
  // Tells what to do, shows the system's screen where the other console joins,
  // and what went wrong if it did. True: somebody has joined, so the game
  // starts with two cabinets. running: false if the program is being closed.
  bool Invite(SDL_Window *window, const Util::Config::Node &config, const Game &game, bool &running);

  bool Active();                              // from Invite() to Stop()
  // With two cabinets to draw, this console's own picture is 1280x720 as well.
  // For this game only; SmallPicture(config, false) puts back what was there.
  void SmallPicture(Util::Config::Node &config, bool on);
  // Starts the second copy, which loads the game at the same time as the first
  void Load(const Game &game, const Util::Config::Node &config, const ROMSet &roms, const char *music);
  // Waits until it has the ROMs. False: something is wrong, the first copy plays alone.
  bool Loaded();
  // folder: where the cabinets' settings are (.nv). A Model 3 cabinet is set up
  // anew each time: the second one gets the first one's settings, but for its
  // place in the link. Two linked Model 2 cabinets have settings of their own,
  // which begin as a copy of the ones for playing alone and are kept.
  // Returns the file of the first cabinet, to be loaded now and saved later.
  std::string GiveCabinets(const Game &game, const std::string &folder);
  // The first cabinet has read its settings and is about to run
  void Go(const Util::Config::Node &config, IEmulator *emulator);

  // While a game runs. Update(): once per frame, before it. Returns something
  // to tell the player for so many seconds, or nothing. test: the button that
  // opens the test menu is held.
  void Pause(bool paused);
  std::string Update(const Util::Config::Node &config, bool test, int &seconds);

  // Before the first cabinet's settings are saved and it is deleted
  void Stop();
}

#endif // __SWITCH2__
#endif // INCLUDED_GAMESHARE_H
