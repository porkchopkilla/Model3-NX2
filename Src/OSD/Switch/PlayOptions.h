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
 * PlayOptions.h
 *
 * Model3NX2 (December 2026): the Video tab. At the top the picture and the
 * settings for even play: the 120 Hz screen and the docked boost. At the bottom
 * a switch that opens a list with all the other settings of the emulator.
 *
 * Not in the list, because they do nothing on this console: full screen,
 * borderless window and window position (there are no windows), the input
 * system, outputs to cabinet hardware, force feedback, and the network board
 * (not built in).
 */

#ifndef INCLUDED_PLAYOPTIONS_H
#define INCLUDED_PLAYOPTIONS_H

#include "Util/NewConfig.h"

namespace PlayOptions
{
  void AddSettings(Util::Config::Node *config);     // the defaults
  void Draw(Util::Config::Node &config);            // the picture
  void DrawSpeed(Util::Config::Node &config);
  void DrawAdvanced(Util::Config::Node &config);
  // Below those: what the advanced setting under the cursor is about. No height
  // while they are hidden.
  float HelpHeight(const Util::Config::Node &config);
  void DrawHelp(const Util::Config::Node &config);

  // VSync = 0, 1 or 2 in Supermodel.ini
  enum { VSyncOff, VSyncOn, VSyncDocked };
  int ReadVSync(const Util::Config::Node &config);
  bool WaitsForScreen(int vsync, bool docked);      // whether it applies there
}

#endif // INCLUDED_PLAYOPTIONS_H
