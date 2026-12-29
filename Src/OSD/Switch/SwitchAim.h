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
 * SwitchAim.h
 *
 * Model3NX2 (December 2026): aiming with the gyro or with the Joy-Con 2 as a
 * mouse, for players 1 and 2. Main thread only. Includes no console headers
 * (see SwitchPlatform.h).
 */

#ifndef INCLUDED_SWITCHAIM_H
#define INCLUDED_SWITCHAIM_H

#ifdef __SWITCH2__

#include <string>
#include <utility>
#include <vector>

namespace SwitchAim
{
  constexpr int kPlayers = 2;

  // Values of the AimSourceP1/P2 settings
  enum Source { Stick = 0, Gyro = 1, Mouse = 2 };

  // The motion sensors there can be. Each has its own zero point: what it
  // reports when it lies still. The last three are those of a second controller.
  enum Sensor { Handheld, ProController, LeftJoyCon, RightJoyCon, ProController2, LeftJoyCon2, RightJoyCon2, kSensors };
  const char *ZeroKey(int sensor);    // its line in Supermodel.ini
  struct Zero;
  std::string ZeroText(const Zero &zero);           // ... and what stands there
  Zero ReadZero(const std::string &text);

  struct Zero                         // degrees per second
  {
    float x = 0.0f, y = 0.0f, z = 0.0f;
    float level = 0.0f;               // degrees: how high its tip points when it lies flat on a table
    bool known = false;               // it was calibrated
    // On the readings as they are (RawGyro.h). Without that the system finds
    // the zero point, and x, y and z are 0. See SetOwnCorrection().
    bool raw = false;
    // Learned from the shots at the target: around the vertical, how much more
    // it reports in the hand than on the table (degrees per second), and how
    // high its tip points when the player aims at the middle of the screen.
    float hand = 0.0f;
    float middle = 0.0f;
    bool middleKnown = false;
  };

  struct Settings
  {
    int source[kPlayers] = { Stick, Stick };
    float gyroSensitivity = 1.0f;     // 1 = 100%
    float handheldSensitivity = 1.0f; // the same, for the console with its Joy-Cons attached
    float mouseSensitivity = 1.0f;
    bool gyroInvertX = false;
    bool gyroInvertY = false;
    Zero zero[kSensors];
  };

  // Turns on what the settings need and centres the aim. Call again whenever
  // a setting changes; what stays the same keeps running.
  void Configure(const Settings &settings);

  // Turns the sensors off. Also done at exit.
  void Stop();

  // Reads the sensors of the controllers in SwitchPads (update that first).
  // Call once per frame. With `hold`, the mouse is read but ignored (the game
  // is paused). The gyro goes on, or it would point somewhere else afterwards.
  void Update(bool hold = false);

  // Puts the player's aim in the middle
  // What it does to up and down depends on the controller. A loose Joy-Con is
  // like a Wii Remote: flat and towards the screen is the middle, from the
  // start and after calibrating. Center() takes the height it is held at, for
  // a screen that stands lower or higher, unless it points somewhere else
  // entirely. Anything held with both hands has no such middle: it is always
  // the way it is held when it is centered.
  void Center(int player);
  // The same, when the player has just shot at the target. That was aimed at
  // with the controller itself, without a pointer on the screen, so it also
  // tells how much the gyro drifts in the hand. See AimMath::HandError.
  void Shot(int player);
  // The game begins now, after the screen with the controls. Until then the
  // controller was being picked up and turned around, so its direction only
  // counts from here. pressed: the player pressed a button, pointing at the
  // screen, so its height counts as well.
  void Begin(int player, bool pressed);
  bool LikeRemote(int player);
  // The player has a gyro that must be told where the screen is. Not with the
  // stick or the mouse, and not in handheld mode: that screen is always right
  // in front of the console.
  bool NeedsTarget(int player);
  int Source(int player);               // Stick, Gyro or Mouse
  // The player would do well to center the aim: there is a gyro, and it was not
  // done just now
  bool WantsCenter(int player);
  // No readings came for a second or more, as after the HOME menu or sleep. The
  // aim is somewhere else then. True once.
  bool TakeLost();

  // Where the player aims, as a fraction of the game's picture. False while
  // the stick should be used: that is the setting, or the controller has no
  // gyro, or the Joy-Con has not been moved as a mouse yet.
  bool Get(int player, float &x, float &y);

  // The player's stick as an aim point
  void StickPosition(int player, float &x, float &y);

  // The setting is the mouse and it has been moved
  bool MouseInUse(int player);

  // The system reports a mouse button of the player's Joy-Con
  bool MouseButton(int player);

  // What this player's aim is doing, for the settings tab
  const char *Status(int player);

  // Measures the zero point of every gyro that is in use, as soon as it lies
  // still for five seconds. Update() does the work. A controller that comes to
  // rest during a game is measured too, without being asked.
  enum class Calibration { Off, Running, Finished, Failed };
  bool CanCalibrate();
  bool RemindToCalibrate();                 // true once per game, when a gyro is used that never was
  void StartCalibration();
  Calibration CalibrationState();
  float CalibrationProgress(int player);    // 0 to 1; -1: this player is not part of it
  bool InHandheld(int player);              // the gyro is that of the console with its Joy-Cons
  // Ends it, also when it is still running. Returns the lines for the settings
  // file: key and value of each zero point that was measured.
  std::vector<std::pair<std::string, std::string>> EndCalibration();

  // The same for zero points that were found or improved without being asked
  std::vector<std::pair<std::string, std::string>> TakeFound();

  // For the log: what happened since the last call, a line each, and the state
  std::vector<std::string> TakeNotes();
  std::string Describe(int player);
}

#endif // __SWITCH2__
#endif // INCLUDED_SWITCHAIM_H
