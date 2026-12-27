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
 * ControllerTab.h
 *
 * Model3NX2 (December 2026): the Controller tab of the settings.
 */

#ifndef INCLUDED_CONTROLLERTAB_H
#define INCLUDED_CONTROLLERTAB_H

#include "Util/NewConfig.h"
#include <string>

namespace ControllerTab
{
  // What the test box shows for one player
  struct AimTest
  {
    bool connected;
    float x, y;             // fraction of the picture
    const char *status;
  };

  // Calibrating the gyro. progress: 0 to 1, below 0 for a player without gyro
  struct Calibration
  {
    bool possible = false, running = false;
    bool handheld = false, joyCon = false;
    float progress[2] = { -1.0f, -1.0f };
    std::string result;               // of the last time
    bool start = false, stop = false; // out: pressed now
  };

  // Draws the tab's controls. Returns true if an aim setting changed.
  bool Draw(Util::Config::Node &config, const AimTest (&test)[2], Calibration &calibration);
}

#endif // INCLUDED_CONTROLLERTAB_H
