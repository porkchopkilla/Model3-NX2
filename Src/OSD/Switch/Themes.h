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
 * Themes.h
 *
 * Model3NX2 (December 2026): how the menus look. The same looks and accent
 * colours as romM2NX, by the same author. A look is the whole style (backdrop,
 * panels, corners, outlines); the accent colour is separate, so any look can be
 * combined with any accent.
 */

#ifndef INCLUDED_THEMES_H
#define INCLUDED_THEMES_H

#ifdef __SWITCH2__

#include "Util/NewConfig.h"
#include "Pkgs/imgui/imgui.h"
#include <string>

namespace Themes
{
  void AddSettings(Util::Config::Node *config);

  // Once per ImGui context. AddFont() takes the console's own font, or ImGui's
  // if there is none. CloseFont() after each context that used it is gone.
  void AddFont();
  void CloseFont();

  // Before each ImGui frame: takes the settings, moves the colours towards
  // theirs, and gives them to the current context. scale: of the outlines and
  // corners. at once: no gliding.
  void Update(const Util::Config::Node &config, float scale = 1.0f, bool atOnce = false);

  // The colour of the cover under the cursor, for the look that follows it
  void Tint(float r, float g, float b);

  // Behind everything, on the whole screen
  void DrawBackdrop();

  // Pieces the menus are made of
  enum class Colour { Text, Dim, Accent, OnAccent, Panel, Bar, Line, Good, Warn, Bad,
                      Solid /* a panel over the backdrop, without transparency */ };
  ImVec4 Get(Colour colour);
  ImU32 Get32(Colour colour, float alpha = 1.0f);
  void DrawPanel(ImDrawList *draw, const ImVec2 &p, const ImVec2 &q);
  void DrawBar(ImDrawList *draw, const ImVec2 &p, const ImVec2 &q, bool lineBelow);
  void DrawSelected(ImDrawList *draw, const ImVec2 &p, const ImVec2 &q);
  float Rounding();                         // of a selected line or a picture
  // A button of the controller, in a circle. Returns its width.
  float DrawKey(ImDrawList *draw, float x, float middle, const char *key);
  float KeyWidth(const char *key);

  // The logo of the game list: the letters have the accent colour, the 3 a
  // colour and a shape that go with the look. All of them can be read on the bar.
  enum class Three { Plain, Pixels, Shadow };
  struct LogoColours { ImVec4 letters, three; Three shape; };
  LogoColours Logo();

  // The Themes tab
  void DrawTab(Util::Config::Node &config);
}

#endif // __SWITCH2__
#endif // INCLUDED_THEMES_H
