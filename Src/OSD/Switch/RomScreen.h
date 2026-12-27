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
 * RomScreen.h
 *
 * Model3NX2 (December 2026): the window that checks the ROM zips on the SD
 * card, one after the other, exactly as starting the game would. Opened from
 * the game list. The result also goes to Log/roms.txt.
 */

#ifndef INCLUDED_ROMSCREEN_H
#define INCLUDED_ROMSCREEN_H

#include <string>
#include <vector>

namespace RomScreen
{
  // xmlFile: Games.xml. zips: paths, as the game list uses them.
  void Open(const std::string &xmlFile, const std::vector<std::string> &zips);
  void Draw();            // every frame
  void Stop();            // before the front end ends: waits for the file being read
}

#endif // INCLUDED_ROMSCREEN_H
