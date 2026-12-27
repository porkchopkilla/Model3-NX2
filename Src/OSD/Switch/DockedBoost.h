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
 * DockedBoost.h
 *
 * Model3NX2 (December 2026): while the console is in the dock, asks the system
 * for higher processor and graphics clocks during a game. Off unless the
 * player turns it on. In handheld mode nothing is changed: a faster graphics
 * chip there made the processor half as fast. In the dock that is checked, and
 * the system's clocks come back if it happens.
 *
 * The rates stay within what the system itself offers for the chip, and under
 * the highest ones published for the console (1.7 GHz and 1.4 GHz). Voltages
 * are the system's business and are not touched. The system's own rates come
 * back when the game ends, when the console leaves the dock and when it gets
 * hot.
 *
 * The idea of holding the rates through clkrst is ovrclock's
 * (https://github.com/Rodpad/ovrclock-tool, MIT). No code of it is used.
 */

#ifndef INCLUDED_DOCKEDBOOST_H
#define INCLUDED_DOCKEDBOOST_H

namespace DockedBoost
{
  enum Level { Off, Medium, High };

  void Start(int level);
  void Stop();            // puts the system's rates back; returns when done
  void Report();          // writes the current rates to the log
}

#endif // INCLUDED_DOCKEDBOOST_H
