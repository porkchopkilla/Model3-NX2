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
 * GameButtons.h
 *
 * Model3NX2 (December 2026): puts the buttons chosen in the Buttons tab into
 * the values a shooting or driving game reads, in place of the [ Global ]
 * Input... mappings. Other games keep those mappings.
 */

#ifndef INCLUDED_GAMEBUTTONS_H
#define INCLUDED_GAMEBUTTONS_H

#ifdef __SWITCH2__

#include "PadLayout.h"
#include <string>
#include "SwitchPads.h"
#include "Util/NewConfig.h"

struct Game;
class CInputs;

namespace GameButtons
{
  // The game type, or GroupCount if its buttons are not set up here
  PadLayout::Group GroupOf(const Game &game);

  // The setting that splits a pair of Joy-Cons between two players (in driving
  // games: that only one of them is used)
  const char *SplitKey(PadLayout::Group group);

  // The game has something for this action to do
  bool InGame(const Game &game, int action);

  // What the action does in this game, in a word or two
  std::string Label(const Game &game, int action);

  // A game (or its variants) by the name of its ROM set
  bool Is(const Game &game, const char *name);

  // Creates the settings with their presets (DefaultConfig)
  void AddSettings(Util::Config::Node *config);

  uint64_t Read(const Util::Config::Node &config, PadLayout::Group group, PadLayout::Hold hold, int action);
  SwitchPads::Setup ReadSetup(const Util::Config::Node &config, PadLayout::Group group);

  // Reads the settings for a game that starts
  void Configure(const Util::Config::Node &config, PadLayout::Group group);

  // Buttons of an action held or newly pressed by a player
  bool Held(int player, int action);
  bool Pressed(int player, int action);
  // The buttons for it as they are printed on the controller; empty: none
  std::string ButtonText(int player, int action);

  // Centers a player's aim when the button for it is pressed. Not while - is
  // held, as - with L or R loads or saves a state.
  void UpdateCenter(int player);

  // Call after CInputs::Poll(), SwitchPads::Update() and SwitchAim::Update()
  void Apply(const Game &game, CInputs *inputs);

  /*
   * L.A. Machineguns, The Ocean Hunter, Gunblade NY, Rail Chase 2 and Behind
   * Enemy Lines draw a sight of their own, and that is where the shots go. Should it not be where the player aims, two points
   * tell how the game's circle follows the gun: at = start + gain * gun, both
   * from 0 to 1 over the picture. The gun is then turned so that it fits.
   */
  struct Match
  {
    bool on = false;
    float startX = 0.0f, gainX = 1.0f, startY = 0.0f, gainY = 1.0f;
  };
  // The Lost World, Virtua Cop 1 and 2 and The House of the Dead draw nothing
  // where a player aims. L.A. Machineguns, The Ocean Hunter, Star Wars Trilogy
  // and the Model 2 games with a mounted gun have a sight of their own.
  bool NeedsCircle(const Game &game);
  // Its line in Supermodel.ini for a player, null: none
  const char *MatchKey(const Game &game, int player);
  Match ReadMatch(const std::string &text);
  // What this player has found, else what is known about the game
  Match SavedMatch(const Game &game, int player, const Util::Config::Node &config);
  std::string MatchText(const Match &match);
  // For the log: "own match", "built in" or "as it comes"
  const char *MatchFrom(const Game &game, int player, const Util::Config::Node &config);
  // The sights of Rail Chase 2 and Behind Enemy Lines do not follow the gun in a
  // straight line. This is known, and comes before a match: where such a game puts its sight for a
  // gun at x, y. In all others that is x, y.
  void Bend(const Game &game, int player, float &x, float &y);
  // gun: the two points the gun was held at (x and y), after Bend(); at: where
  // the game's circle was then. False if that makes no sense.
  bool SolveMatch(const float (&gun)[2][2], const float (&at)[2][2], Match &match);
  void SetMatch(int player, const Match &match);

  // While matching: the gun stays at this point, and does not shoot
  void HoldGun(int player, bool hold, float x = 0.5f, float y = 0.5f);
  // Where the player aims, for our circle, in a game with an analog gun
  bool AimPoint(int player, float &x, float &y);

  // The Pause menu button was pressed
  bool PausePressed();
}

#endif // __SWITCH2__
#endif // INCLUDED_GAMEBUTTONS_H
