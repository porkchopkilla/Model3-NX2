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
 * SwitchDisplay.h
 *
 * Model3NX2 (December 2026): asks the system for the handheld screen's 120 Hz
 * mode with a variable refresh rate (VRR). The games still run at their own
 * speed: a frame is shown when it is ready, instead of at the next sixtieth of
 * a second. On a TV everything stays at 60 Hz.
 */

#ifndef INCLUDED_SWITCHDISPLAY_H
#define INCLUDED_SWITCHDISPLAY_H

namespace SwitchDisplay
{
  // Call once per frame during a game: follows the console in and out of the
  // dock. fast: the player wants 120 Hz.
  void Update(bool fast);

  bool Docked();

  // Back to 60 Hz, before the window is closed
  void Stop();

  // Writes what the screen does to the log
  void Report();

  // What the screen does just now. Goes to a system service: not every frame.
  bool Now(unsigned &hz, bool &variable);
}

#endif // INCLUDED_SWITCHDISPLAY_H
