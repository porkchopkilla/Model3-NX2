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
  void Prepare();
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
  // file: the first cabinet's settings (.nv). The second gets the same ones,
  // but for its place in the link.
  bool GiveCabinet(const Game &game, const std::string &file, const std::string &copy);
  void Go(const Util::Config::Node &config);

  // While a game runs. Update(): once per frame. Returns something to tell the
  // player, once, or nothing.
  void Pause(bool paused);
  std::string Update(const Util::Config::Node &config);

  void Stop();
}

#endif // __SWITCH2__
#endif // INCLUDED_GAMESHARE_H
