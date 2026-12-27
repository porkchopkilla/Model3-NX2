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
 * UpdateScreen.h
 *
 * Model3NX2 (December 2026): what the front end shows of the updater
 * (Updater.h): a hint in the game list, a window to update from, and a few
 * lines in the General tab.
 */

#ifndef INCLUDED_UPDATESCREEN_H
#define INCLUDED_UPDATESCREEN_H

#include <string>
#include "Util/NewConfig.h"

namespace UpdateScreen
{
  // The front end opened: looks for a new version if the player wants that
  void Start(const Util::Config::Node &config);

  // For the game list, empty if there is nothing new
  std::string Hint();

  // Opens the window at the next Draw()
  void Open();

  // Draws the window if it is open. Call every frame, at the level of the main
  // window. inGameList: a new version may open it by itself, once. Returns
  // true if the program should start again.
  bool Draw(Util::Config::Node &config, bool inGameList);

  void DrawSettings(Util::Config::Node &config);
}

#endif // INCLUDED_UPDATESCREEN_H
