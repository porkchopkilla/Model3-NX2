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
 * ThreadStacks.h
 *
 * Model3NX2 (December 2026): room for the threads of the graphics driver.
 *
 * A thread that does not say how much stack it needs gets 128 KB from libounce.
 * Mesa's threads do not say, and compile shaders, for which Linux gives them
 * 8 MB. A stack that runs out ends the program without any report, because the
 * report needs the same stack. ThreadStacks.c gives such threads 1 MB (see
 * --wrap in Makefile.switch2) and measures what they use.
 *
 * It can end them, too. A program that ends for good takes its threads with it,
 * so a library may leave one that waits for something which never comes. But
 * this program starts anew in the same process, by itself (StartAnew.h) or over
 * the homebrew loader: such a thread and its stack would stay.
 */

#ifndef INCLUDED_THREADSTACKS_H
#define INCLUDED_THREADSTACKS_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define THREADSTACKS_NAME 16

// What is known about one of them, for the log
typedef struct
{
  unsigned number, maker;               // from 1 in the order they were made, and by which; 0: another thread
  unsigned ms;                          // when, after the first
  char during[56];                      // what the program was doing then
  char name[THREADSTACKS_NAME];         // of the driver's queue it works for, if it does
  uint64_t code, words[2];              // where it begins, and what it was given
  bool waiting;
  bool program;                         // one of the program, not of a library
  uint64_t sp, top;                     // the part of the stack to look at
} ThreadLeft;

// The most any of them has used so far, in KB, and how many there have been.
unsigned ThreadStacksDeepest(unsigned *threads);

// For the very end, when nothing uses any of them any more: ends those that
// still wait for something, and gives their stacks back. Returns how many.
// Those of libraries stay if only the program is to end.
unsigned ThreadStacksEndLeft(void (*say)(const ThreadLeft *thread), bool program);

// How many threads of the program there are. It makes one between
// ThreadStacksLearn(true) and (false), at the start, to show what they are like.
unsigned ThreadStacksLeft(void);
void ThreadStacksLearn(bool learn);

#ifdef __cplusplus
}
#endif

#endif // INCLUDED_THREADSTACKS_H
