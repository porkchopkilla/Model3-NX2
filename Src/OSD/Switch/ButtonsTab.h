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
 * ButtonsTab.h
 *
 * Model3NX2 (December 2026): the Buttons tab of the settings.
 */

#ifndef INCLUDED_BUTTONSTAB_H
#define INCLUDED_BUTTONSTAB_H

#include "PadLayout.h"
#include "Util/NewConfig.h"
#include <string>

namespace ButtonsTab
{
  // The game type shown, for reading the controllers the same way
  PadLayout::Group ShownGroup();

  // Draws the tab. held: buttons down on any controller. players: what each
  // player has and presses. Returns true if a setting changed.
  bool Draw(Util::Config::Node &config, uint64_t held, const std::string (&players)[2]);

  // A button is being chosen: other uses of the controller must wait
  bool Choosing();
}

#endif // INCLUDED_BUTTONSTAB_H
