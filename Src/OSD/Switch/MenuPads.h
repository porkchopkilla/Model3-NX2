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
 * MenuPads.h
 *
 * Model3NX2 (December 2026): a single Joy-Con in the game list and the settings,
 * used as in the pause menu: its stick moves the cursor, a pointer follows its
 * gyro, A or Right on the D-pad chooses, B or Down goes back. SDL turns a single
 * Joy-Con on its side, so ImGui's own gamepad support is of no use for it. A pair
 * and the Pro Controller go on using that.
 */

#ifndef INCLUDED_MENUPADS_H
#define INCLUDED_MENUPADS_H

#ifdef __SWITCH2__

#include "PadLayout.h"
#include "Util/NewConfig.h"

namespace MenuPads
{
  struct State
  {
    bool single = false;        // somebody has a single Joy-Con
    PadLayout::Hold hold = PadLayout::Pair;   // ... which one, for the hints
    bool pointing = false;      // the pointer was used last, not the stick
    // Pressed just now. Only while single: ImGui knows about the others.
    bool settings = false, quit = false, check = false, update = false, back = false;
    int tab = 0;                // -1 or 1
  };

  // Once per frame, just before ImGui::NewFrame(). SwitchPads must be set up;
  // this updates it. aim: the gyro may be used for the pointer (the Controller
  // tab uses it itself). listening: a button is being chosen, which must not do
  // anything here.
  void Update(const Util::Config::Node &config, bool aim, bool listening);
  const State &Get();

  // In a window that scrolls: goes on while the pointer is at its upper or
  // lower edge
  void ScrollAtEdges();

  void DrawPointers();
  void Stop();                  // the sensors, before a game
}

#endif // __SWITCH2__
#endif // INCLUDED_MENUPADS_H
