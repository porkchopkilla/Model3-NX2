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
 * Notice.h
 *
 * Model3NX2 (December 2026): tells the player why a game did not start. The
 * program ends then and starts again with the game list, so the text waits in a
 * file in between.
 */

#ifndef INCLUDED_NOTICE_H
#define INCLUDED_NOTICE_H

#include <string>

namespace Notice
{
  const char *File();                       // where it waits
  void Leave(const std::string &text);      // for the next start
  void Take();                              // at the start: reads and removes it
  void Draw();                              // the window, while there is something to say
}

#endif // INCLUDED_NOTICE_H
