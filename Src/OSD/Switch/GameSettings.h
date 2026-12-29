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
 * GameSettings.h
 *
 * Model3NX2 (December 2026): the settings in the pause menu. This part knows
 * what the settings are, what they can be and how to change them; InGameMenu
 * shows them, and Main.cpp carries the changes out while the game waits. No
 * console headers, so it can be tested on a PC.
 *
 * Not here, because they only work from the start of a game: the 3D engine,
 * the recompiler, the processor's speed and the threads. They stay in the
 * Video tab of the game list.
 */

#ifndef INCLUDED_GAMESETTINGS_H
#define INCLUDED_GAMESETTINGS_H

#include "PadLayout.h"
#include "Util/NewConfig.h"
#include <string>
#include <utility>
#include <vector>

struct Game;

namespace GameSettings
{
  enum Page { Video, Speed, Controls, Buttons, Sound, PageCount };

  // What has to be done after a change. Everything else is read all the time.
  enum Effect : unsigned
  {
    None    = 0,
    Picture = 1,      // new renderers, and maybe a new window size
    Timing  = 2,      // frame rate and the resolution that drops
    Clocks  = 4,      // faster clocks
    Aiming  = 8,
    Pads    = 16,     // buttons and Joy-Cons
    Match   = 32,     // lay our aim on the game's own circle, in the game
    Matched = 64,     // the result has changed
    Calibrate = 128   // the gyro, in the menu
  };

  // What the menu needs to know about the game that is running
  struct Context
  {
    bool aimed = false;                             // has something to aim
    bool gunGame = false;
    const char *match[2] = {};                      // the settings (one a player) for a game that draws a sight of its own
    bool wheel = false;                             // a steering wheel with force feedback
    bool music = false;                             // has a music board with its own volume
    PadLayout::Group group = PadLayout::GroupCount; // whose buttons can be changed
    PadLayout::Hold hold = PadLayout::Pair;         // how player 1 holds the controller now
    const Game *game = nullptr;                     // to list only the buttons it has
  };

  struct Line
  {
    int id;               // for Change(), or the action of a button line
    std::string label;
    std::string value;    // empty for something to press
    std::string help;
    bool enabled = true;
  };

  const char *PageName(Page page);
  bool HasPage(Page page, const Context &context);
  std::vector<Line> Lines(Page page, const Util::Config::Node &config, const Context &context);

  // step: -1 or 1; an on/off setting only turns. Returns Effects.
  unsigned Change(Page page, int id, int step, Util::Config::Node &config, const Context &context);

  // The last line of the Buttons page puts the presets back. The others wait
  // for a button: SetButton() makes it the only one for that action and takes
  // it off others. note: which ones, to show to the player.
  constexpr int kPreset = -1;
  unsigned SetButton(int action, uint64_t button, Util::Config::Node &config, const Context &context, std::string &note);

  // For what the menu finds out itself, like the zero point of a gyro
  void SetText(const std::string &key, const std::string &value, Util::Config::Node &config);

  // Everything that was changed since the last call, as it goes in the ini file
  std::vector<std::pair<std::string, std::string>> TakeChanges();
}

#endif // INCLUDED_GAMESETTINGS_H
