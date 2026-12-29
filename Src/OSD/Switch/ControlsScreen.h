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
 * ControlsScreen.h
 *
 * Model3NX2 (December 2026): the whole screen shows two Joy-Cons and what each
 * button does in this game, while the game loads and from the pause menu. It is
 * drawn from the button settings, so it is right for changed buttons as well.
 */

#ifndef INCLUDED_CONTROLSSCREEN_H
#define INCLUDED_CONTROLSSCREEN_H

#ifdef __SWITCH2__

#include "Game.h"
#include "PadLayout.h"
#include "Util/NewConfig.h"
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

struct SDL_Window;
#include "Pkgs/imgui/imgui.h"

namespace ControlsScreen
{
  void AddSettings(Util::Config::Node *config);

  // "This game is meant to be played with ..."
  // What stands between two stars is to be bold.
  std::string MeantFor(const Game &game);

  // While a game loads, with the window and the OpenGL context of the game list.
  // Open() draws the first picture. Does nothing if it is turned off.
  void Open(SDL_Window *window, const Util::Config::Node &config, const Game &game);
  bool IsOpen();
  void Frame();                           // draws it again: still loading
  // Does the work on a thread of its own and draws meanwhile
  void During(const std::function<void()> &work);
  // The game is ready: shows the buttons of the controllers that were chosen
  // and counts down. With a gyro, ten seconds, and there is a target to shoot
  // at. Returns when that is over or a button was pressed, and
  // that is released. every: called once per picture. begin: once for each
  // player, when that player presses the button or at the end. Returns false if
  // the program is being closed.
  bool Ready(const Util::Config::Node &config, const Game &game, int seconds, const std::function<void()> &every,
             const std::function<void(int player, bool pressed)> &begin);
  void Close();                           // before the OpenGL context goes

  // For GameShare. The screen for the other player while the game loads: what
  // the buttons do there. Not shown here, but read back: RGBA, the lowest line
  // first. hold: how that player holds the controller.
  bool Picture(SDL_Window *window, const Util::Config::Node &config, const Game &game, PadLayout::Hold hold, int width, int height,
               std::vector<uint8_t> &pixels);

  // Draws one picture of something else with the same font and look, and shows
  // it. s: 1 on a screen that is 720 high.
  void Canvas(SDL_Window *window, const Util::Config::Node &config, const std::function<void(ImDrawList *draw, const ImVec2 &size, float s)> &paint);
  // A line of text that gets smaller if it does not fit into the room. at: -1
  // starts at x, 0 has x in the middle, 1 ends there. Returns its width.
  float DrawLine(ImDrawList *draw, int at, float x, float middle, float room, float size, ImU32 colour, const std::string &text);
  // Several lines, broken where they have to be, and smaller until they fit
  // into the box. Returns the height.
  float DrawText(ImDrawList *draw, const ImVec2 &from, float width, float height, float size, ImU32 colour, const std::string &text);
  float DrawHint(ImDrawList *draw, float x, float middle, const char *key);     // a key, and its width

  /*
   * "Point and shoot": who aims with a gyro points the controller itself at a
   * target in the middle of the screen and shoots, so that the program knows
   * where the screen is. There is no pointer on it, on purpose: a player would
   * steer that to the target, and the controller would still point elsewhere.
   * It waits for every player who is part of it.
   */
  struct AimStep
  {
    static constexpr int kPlayers = 2, kSeconds = 10;
    bool joined[kPlayers] = {}, done[kPlayers] = {};
    PadLayout::Hold hold[kPlayers] = {};
    bool remote[kPlayers] = {};           // points like a gun: a loose Joy-Con
    // Has a controller, but aims without a gyro: "stick" or "mouse". Nobody
    // waits for this player, and the picture says why.
    const char *without[kPlayers] = {};

    void Join(bool secondPlayer);         // looks who is there
    int Count() const { return int(joined[0]) + int(joined[1]); }
    int Waiting() const;                  // the first player who has not shot yet, -1: nobody
    bool Someone() const { return (joined[0] && done[0]) || (joined[1] && done[1]); }
    // The buttons that shoot, and those to go on without the other player
    // once one of the two has shot
    static uint64_t ShotButtons(PadLayout::Hold hold);
    static uint64_t SkipButtons(PadLayout::Hold hold);
    const char *SkipKey() const;
    std::string SkipText() const;
    void Log() const;                     // who has shot
  };
  // unit: height of the text; s: 1 on a screen that is 720 high; time: seconds;
  // boxes: the middle of the "P1 READY" boxes, and boxScale how large they are
  void DrawAimStep(ImDrawList *draw, const ImVec2 &target, float unit, float s, float time, const AimStep &step, float boxes, float boxScale);
  // Two lines under it, for the pause menu
  void DrawAimFoot(ImDrawList *draw, float middle, float y, float unit, float s, const AimStep &step, int seconds);

  // In the pause menu: draws it in the present ImGui frame
  void DrawInMenu(const Util::Config::Node &config, const Game &game);
}

#endif // __SWITCH2__
#endif // INCLUDED_CONTROLSSCREEN_H
