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
 * RunState.h
 *
 * Model3NX2 (December 2026): what the program was doing, so that a crash leaves
 * something to look at. Every step of starting a game is written to
 * Log/state.txt, and the details of a crash to Log/crash.txt. The next start
 * adds them to the end of Log/Problem.log, with the last lines of the other
 * logs (see LogFiles.h).
 *
 * On the SD card (sdmc:/) only, like everything else.
 */

#ifndef INCLUDED_RUNSTATE_H
#define INCLUDED_RUNSTATE_H

#include <string>

namespace RunState
{
  enum class Stage : char
  {
    GameList = 'L',     // nothing lost if it ends here
    Chosen   = 'G',     // a game is starting, nothing of it in Supermodel.log yet
    Starting = 'S',     // ... and Supermodel.log has a part about it
    Playing  = 'P',     // may just have been closed from the HOME Menu
    Closing  = 'C',
    Ending   = 'E',     // back to the game list; Handover.cpp adds when that was
    Failed   = 'F'      // ended by itself; the player has been told
  };

  // At the start, in the program's folder, before the output of this run is
  // added to the logs: keeps what is worth it, and arms the crash report
  // A step that takes longer than it should is noted in the report as well:
  // the program hung rather than crashed.
  void Begin();
  void Step(Stage stage, const std::string &what);
  void End(bool toGameList);      // nothing went wrong
  const char *Now();    // what is going on, for the report
  // A frame of the game is done. While one is played, how far it got is written
  // to Log/state.txt every now and then by another thread: some crashes end the
  // program without giving it a chance to say anything.
  void Frame();

  // What a thread is doing in the first frames, for the same reports. Costs
  // next to nothing. The text must stay where it is (a literal).
  enum Who { Drawing, MainBoard, WhoCount };
  extern const char *volatile doing[WhoCount];
}

// For the emulator's own files, which are the same on every platform
#define RUNSTATE_DOING(who, what) (RunState::doing[RunState::who] = (what))

#endif // INCLUDED_RUNSTATE_H
