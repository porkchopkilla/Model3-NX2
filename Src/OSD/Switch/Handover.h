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
 * Handover.h
 *
 * Model3NX2 (December 2026): the way back to the game list over the homebrew
 * loader. Since 1.0 it is only for after an update, and in case that the program
 * cannot start anew by itself (StartAnew.h).
 *
 * The program ends, and the loader starts it again in the same process and the
 * same memory. Whatever the program did not give back is in the way then, and
 * the console shows an error. So the very last thing the program does is to look
 * at itself as the loader will: is all of the memory plain memory again, and are
 * all threads gone? The answer goes to System.log. A thread that somebody forgot
 * is ended (ThreadStacks.h).
 *
 * After GameShare a second emulator, a second recompiler and the memory of two
 * system services have to go as well. If something of that stays, the program
 * closes to the HOME Menu instead, which gives everything back for certain.
 */

#ifndef INCLUDED_HANDOVER_H
#define INCLUDED_HANDOVER_H

#ifdef __SWITCH2__

namespace Handover
{
  void Begin();             // at the start, once the log is open
  void GameShareUsed();     // there was a second cabinet
  void ToGameList();        // this is not the end: the loader starts the program again
  bool Returning();
  void OverTheLoader();     // that way after all: closes the window, too
}

#endif // __SWITCH2__
#endif // INCLUDED_HANDOVER_H
