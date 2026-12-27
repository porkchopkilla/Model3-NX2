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
 * GamePresets.h
 *
 * Model3NX2 (December 2026): settings that suit each game, so that it plays
 * well without being set up. Two kinds, each with a switch of its own that is
 * on by default:
 *
 * - GraphicsPresets: resolution, supersampling, render scale, and how far the
 *   3D resolution may drop.
 * - ControlPresets: gun games are aimed with the gyro, the others are played
 *   with the stick. What a player chooses for gun games (GunAimP1, GunAimP2)
 *   does not carry over to the others.
 *
 * They only change the settings of the running game. The player's own stay in
 * Supermodel.ini as they are, and are used when the switch is off.
 */

#ifndef INCLUDED_GAMEPRESETS_H
#define INCLUDED_GAMEPRESETS_H

#ifdef __SWITCH2__

#include "Util/NewConfig.h"
#include <string>

struct Game;

namespace GamePresets
{
  void AddSettings(Util::Config::Node *config);

  struct Picture { int width, height; bool fullScreen; };
  Picture PictureFor(const Game &game, bool docked, bool wide);

  bool Graphics(const Util::Config::Node &config);      // the two switches
  bool Controls(const Util::Config::Node &config);
  // Settings the graphics preset decides
  bool Owns(const std::string &key);
  // The setting that has a gun game's aim for player 0 or 1
  const char *AimKey(const Util::Config::Node &config, int player);

  // At the start of a game: remembers the player's own settings, then puts the
  // presets in their place, where they are switched on
  void Apply(Util::Config::Node &config, const Game &game, bool docked);
  void SetDocked(bool docked);
  // A switch was turned during the game, and has its new value already
  void Turned(Util::Config::Node &config, const std::string &key, bool on);
  void Again(Util::Config::Node &config);     // the presets once more
  // Whether the game that was started gets our aim circle. The game alone decides:
  // there is no setting for it.
  bool Circle();
  std::string Describe(const Util::Config::Node &config);     // for the log
}

#endif // __SWITCH2__
#endif // INCLUDED_GAMEPRESETS_H
