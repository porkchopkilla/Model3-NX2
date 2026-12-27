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
 * InGameMenu.h
 *
 * Pause menu of the Switch build, opened with - and + during a game:
 * Save State, Load State, aim options in gun games, Exit, Quit, back to the
 * game. It draws with its own Dear ImGui context over the last emulated frame.
 *
 * Switch 2: it is driven by the players' controllers as SwitchPads sees them,
 * so one Joy-Con is enough: A, or Right on a left Joy-Con, confirms, and B, or
 * Down, goes back. A player who aims with the gyro or the Joy-Con mouse gets a
 * pointer (SwitchAim); update both before calling Update(). It also has the
 * settings that can be changed during a game (GameSettings).
 */

#ifndef INCLUDED_INGAMEMENU_H
#define INCLUDED_INGAMEMENU_H

#ifdef __SWITCH__

#ifdef __SWITCH2__
#include "GameSettings.h"
struct Game;
#endif

namespace InGameMenu
{
  // Exit goes back to the game list, Quit closes the program
  // The menu stays open after SlotChanged, SettingChanged and
  // ChangeControllers
  enum class Action { None, SlotChanged, SettingChanged, ChangeControllers, MatchCircle, SaveState, LoadState, Exit, Quit, Cancel };

  // Aim options, and what the menu needs to know about the game (Switch 2)
  struct AimOptions
  {
    bool show = false;                // a game that is aimed. Others only get the choice of pointer
    bool gunGame = false;             // for two players
    bool player2 = false;             // a second controller is connected
    int source[2] = { 0, 0 };         // SwitchAim::Source
    bool split = false;               // a pair of Joy-Cons is shared by two players
    bool sideways = false;            // one Joy-Con is held sideways in this game
    bool linked = false;              // with the cabinet of another console: no saved states
    float picture[4] = {};            // where the game's picture is in the window: x, y, width, height
  };

  // hasSaveState: a state file exists for this game in the current slot
  // (Load State is enabled); slot: the save state slot shown in the title
  void Open(bool hasSaveState, int slot, const AimOptions &aim = AimOptions());
  void SetPlayer2(bool connected);    // after ChangeControllers
#ifdef __SWITCH2__
  // The settings to change, before Open(). The menu writes in config itself and
  // returns SettingChanged; TakeEffects() then says what has to be done about it.
  void UseSettings(Util::Config::Node *config, const GameSettings::Context &context, const Game *game = nullptr);
  unsigned TakeEffects();
  void SetAimOptions(const AimOptions &aim);    // after a setting changed them
  // After Open(): only the target, for a gyro that has lost its direction. The
  // same comes when the menu is left. When everybody has shot, or after ten
  // seconds, the game goes on.
  void OnlyTarget();
#endif
  bool IsOpen();
  int CurrentSlot();
  void SetHasSaveState(bool hasSaveState);

  // Call once per frame while open. Returns the chosen action once the
  // buttons used to choose it are released (so the game does not see them),
  // and closes the menu; None while the player is still choosing.
  Action Update();

  // Short message shown at the bottom of the screen for a couple of seconds
  void ShowMessage(const char *text, int seconds = 2);

  // Draws the menu and/or the message over the current frame (end of frame,
  // before the buffer swap). width, height: size of the window in pixels.
  void Draw(int width, int height);

  // Frees the ImGui context and its GL objects (end of the game)
  void Shutdown();
}

#endif // __SWITCH__
#endif // INCLUDED_INGAMEMENU_H
