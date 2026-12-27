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
 * Rows.h
 *
 * Model3NX2 (December 2026): the lines of the settings. All of them look and
 * work alike: the name on the left, a switch, a value or a slider on the right,
 * what it is about in small type below the name, and the whole line lights up
 * under the cursor. They are as wide as the window they are in.
 */

#ifndef INCLUDED_ROWS_H
#define INCLUDED_ROWS_H

#ifdef __SWITCH2__

#include "Pkgs/imgui/imgui.h"

namespace Rows
{
  // Space above it, unless it is the first thing in its window
  void Heading(const char *text);
  // Small text over the full width, below a line or by itself
  void Note(const char *text);

  // Each returns whether the value was changed. As in ImGui, what follows ## in
  // a label is not shown. about: may be null.
  bool Switch(const char *label, bool *value, const char *about = nullptr);
  bool Choice(const char *label, int *index, const char *const *names, int count, const char *about = nullptr);
  bool Slider(const char *label, int *value, int low, int high, const char *format = "%d", const char *about = nullptr);
  bool Slider(const char *label, float *value, float low, float high, const char *format = "%.0f", const char *about = nullptr);
  // Something to do rather than to set. Returns whether it was chosen.
  bool Press(const char *label, const char *value = "", const char *about = nullptr);

  float Indent();             // of the names from the left edge

  // The cursor or a pointer is on the last line. Also if it is greyed out.
  bool Under();
}

#endif // __SWITCH2__
#endif // INCLUDED_ROWS_H
