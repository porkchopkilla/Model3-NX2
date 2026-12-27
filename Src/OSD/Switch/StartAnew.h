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
 * StartAnew.h
 *
 * Model3NX2 (December 2026): back to the game list without leaving.
 *
 * The emulator keeps a lot in global variables and was never made to run twice.
 * Up to 0.9.4 the program therefore ended after each game, and the homebrew
 * loader started it again. That goes well most of the time. But everything is
 * taken down and set up again for it, and now and then the program did not come
 * back.
 *
 * Now the program stays. Its global variables get the values back that they had
 * at the start, and it begins from the top, as if it had just been started. The
 * libraries keep theirs: the window, the graphics driver and the connections to
 * the system are the same ones all along.
 *
 * Makefile.switch2 has the linker put the variables of the program in one place
 * (Switch2/program-ld.awk), apart from those of the libraries and of the few
 * files that stay as they are: this one, ThreadStacks.c, LentMemory.c,
 * GpuSession.cpp and Handover.cpp.
 *
 * The homebrew loader still does it after an update, and if this way ever fails
 * (kGiveUp).
 */

#ifndef INCLUDED_STARTANEW_H
#define INCLUDED_STARTANEW_H

#ifdef __SWITCH2__

struct SDL_Window;

// Main.cpp: the program itself. main() is in StartAnew.cpp.
extern "C" int ProgramMain(int argc, char **argv);

namespace StartAnew
{
  // There once this way did not work. Relative, like ROMs/.
  extern const char *const kGiveUp;

  bool Possible();
  // ProgramMain() is to run again after it returned, with this window
  void Ask(SDL_Window *window, void *glContext);
  bool Asked();
  // The window of the last time, or null
  SDL_Window *TakeWindow(void **glContext);
  unsigned Times();         // so far
}

#endif // __SWITCH2__
#endif // INCLUDED_STARTANEW_H
