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
 **
 ** Supermodel is distributed in the hope that it will be useful, but WITHOUT
 ** ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 ** FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License for
 ** more details.
 **
 ** You should have received a copy of the GNU General Public License along
 ** with Supermodel.  If not, see <http://www.gnu.org/licenses/>.
 **/

/*
 * Rumble.h
 *
 * Model3NX2 (December 2026): the force feedback of the racing cabinets, felt
 * in the Joy-Cons or the Pro Controller. What is felt is worked out in
 * WheelFeel.h; this sends it to the controller of player 1.
 */

#ifndef INCLUDED_RUMBLE_H
#define INCLUDED_RUMBLE_H

#ifdef __SWITCH2__

#include "WheelFeel.h"
#include <cstdint>

namespace Rumble
{
  enum Strength { Off, Light, Normal, Strong };

  // The setting, 0 to 3
  constexpr const char *kSetting = "Rumble";

  // A game with a wheel starts. The board says how to read its commands.
  void Start(CWheelFeel::Board board);

  // From the main board's thread (Model 2): a byte for the drive board
  void Command(uint8_t data);

  // From the drive board's thread (Model 3): a ForceFeedbackCmd (Input.h)
  void Force(int kind, float value);

  // Model 3: whether the wheel's drive board is to run its program. Off, the
  // game gets no answer from it, as before there was a rumble.
  bool WantsWheelBoard();
  void SetWantsWheelBoard(bool wanted);

  // Once per frame. wheel: -1 to 1. Not playing: silence
  void Update(int strength, bool playing, float wheel);

  // The end of the game; writes to the log what there was
  void Stop();
}

#endif // __SWITCH2__
#endif // INCLUDED_RUMBLE_H
