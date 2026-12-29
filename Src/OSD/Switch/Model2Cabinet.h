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
 * Model2Cabinet.h
 *
 * Model3NX2 (December 2026): sets up a Model 2 cabinet as one of the two that
 * GameShare links, as its operator would in the test menu: the first is the
 * master, the second its slave, each with a number of its own.
 *
 * A game that has never run has no settings yet. Then this waits until it has
 * written its own, changes those and starts the game anew.
 *
 * Both copies of the emulator (GuestCopy.h) have one of these for their game.
 */

#ifndef INCLUDED_MODEL2CABINET_H
#define INCLUDED_MODEL2CABINET_H

#include "Model2Settings.h"

#include <cstdint>
#include <string>
#include <vector>

class CModel2;
struct Game;

class Model2Cabinet
{
public:
  // ByHand: this game's settings are not known, or it did not work out
  enum State { ByHand, Working, Ready };

  // Two cabinets of this game can be linked
  static bool CanLink(const Game &game);
  // What the players do in the test menu if it has to be done by hand
  static const char *Steps(const Game &game);

  // cabinet: 0 or 1
  Model2Cabinet(CModel2 *model2, int cabinet);

  // The game's saved memory is there, and it does not run yet
  void Start();
  // Between two frames. True: the settings have changed, start the game anew.
  bool Frame();
  State GetState() const { return m_state; }

  // For the log: what the game has saved, so that more can be set up for the
  // players. The second is for a cabinet that is not linked.
  void Report() const;
  static void Report(CModel2 *model2, const char *who);

private:
  enum Step { Waiting, Checking, Done };

  std::vector<uint8_t> Read(int place) const;
  void Write(int place, const std::vector<uint8_t> &memory);
  bool Change();
  void GiveUp(const char *why);

  CModel2 *const m_model2;
  const int m_cabinet;
  const Model2Settings::Layout *m_layout = nullptr;
  State m_state = ByHand;
  Step m_step = Done;
  int m_frames = 0;                             // in this step
  int m_tries = 0;
  bool m_changed = false;                       // by the last Change()
  std::vector<uint8_t> m_seen[2];               // when they were last looked at
  int m_steady = 0;                             // since when they have been the same
};

#endif // INCLUDED_MODEL2CABINET_H
