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
 * RomCheck.h
 *
 * Model3NX2 (December 2026): what is wrong with a ROM zip that cannot be opened
 * or read. Looks at the file itself: what kind of file it is, whether its end
 * is there, and whether parts of it are blank.
 */

#ifndef INCLUDED_ROMCHECK_H
#define INCLUDED_ROMCHECK_H

#include <string>

namespace RomCheck
{
  struct Finding
  {
    std::string text;       // for the player, empty if the file looks complete
    std::string details;    // for the log: size, checksum, first bytes
  };

  // Reads the whole file: some seconds
  Finding Look(const std::string &path);
}

#endif // INCLUDED_ROMCHECK_H
