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
 * LogFiles.h
 *
 * Model3NX2 (December 2026): the three files in Log/, each of which goes on
 * from one start of the program to the next:
 *
 *   Supermodel.log   every game that was played: settings, speed, aiming
 *   Problem.log      only crashes and games that did not start
 *   System.log       what the graphics driver, the updater and the game list say
 *
 * Every start and every game begins with a line of equals signs, the date and
 * the version. A file that has become too large loses its oldest part.
 *
 * On the SD card (sdmc:/) only, like everything else.
 */

#ifndef INCLUDED_LOGFILES_H
#define INCLUDED_LOGFILES_H

#include <string>

namespace LogFiles
{
  extern const char *const kGames;          // relative, like ROMs/
  extern const char *const kProblems;
  extern const char *const kSystem;

  // At the start, before any of them is open. Takes over the numbered files of
  // the versions up to 0.4.5, and shortens what is too long.
  void Prepare();

  // The line that begins a part: "======== 2026-12-25 00:23:11  0.4.6  what"
  std::string Heading(const std::string &what);

  // The newest part of a file, but not more than its last `most` lines
  std::string Newest(const char *file, int most);

  // Adds to the end of a file
  bool Append(const char *file, const std::string &text);
  // The first line of a game in its log. If that file cannot be written it is put
  // aside for a new one. Says in System.log how large it is, or what is wrong.
  void Begin(const char *file, const std::string &text);
}

#endif // INCLUDED_LOGFILES_H
