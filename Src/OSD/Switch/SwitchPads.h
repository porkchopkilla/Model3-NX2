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
 * SwitchPads.h
 *
 * Model3NX2 (December 2026): what players 1 and 2 hold. With `split`, one pair
 * of Joy-Cons is shared: each player gets one half, with its own stick, gyro
 * and mouse. The pair is split here and not by the system, so the menus keep
 * both halves and the system's controller screen does not open. Main thread
 * only. Includes no console headers (see SwitchPlatform.h).
 */

#ifndef INCLUDED_SWITCHPADS_H
#define INCLUDED_SWITCHPADS_H

#ifdef __SWITCH2__

#include "PadLayout.h"

namespace SwitchPads
{
  constexpr int kPlayers = 2;

  struct Setup
  {
    bool split = false;
    bool player1Left = false;     // player 1 has the left Joy-Con of a split pair
  };

  struct View
  {
    bool connected = false;
    bool shared = false;          // one half of a pair that is split
    PadLayout::Hold hold = PadLayout::Pair;
    uint64_t held = 0;            // only buttons of this player's half
    uint64_t down = 0;            // newly pressed
    float stickX = 0.0f;          // -1 to 1, right and up are positive
    float stickY = 0.0f;
    float rightX = 0.0f;          // the right stick of a pair
    float rightY = 0.0f;
  };

  void Configure(const Setup &setup);

  // Reads the controllers. Call once per frame, before the views are used.
  void Update();

  const View &Get(int player);

  // The pair is split between the players right now
  bool IsSplit();

  // The buttons for the pause menu: - and + together. While the pair is split
  // they are the two players' Start buttons, so they must be held for half a
  // second. A single Joy-Con has only one of them: held for a second.
  bool MenuCombo();

  // Buttons held on any controller, for choosing a button in the settings
  uint64_t AnyHeld();
}

#endif // __SWITCH2__
#endif // INCLUDED_SWITCHPADS_H
