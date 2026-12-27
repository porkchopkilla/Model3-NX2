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
 * Updater.h
 *
 * Model3NX2 (December 2026): finds, downloads and installs a newer release
 * from the project's GitHub page. The network is used by a thread of its own,
 * only while the game list is open. Certificates are checked against the
 * console's own list. Includes no console headers (see SwitchPlatform.h).
 */

#ifndef INCLUDED_UPDATER_H
#define INCLUDED_UPDATER_H

#ifdef __SWITCH2__

#include <cstdint>
#include <string>

#define UPDATER_REPOSITORY "porkchopkilla/Model3-NX2"

namespace Updater
{
  enum class State
  {
    Idle,
    Checking,
    UpToDate,       // also: no release has been published yet
    Available,
    Downloading,
    Ready,          // downloaded and checked: Install()
    Installed,      // starts with the next launch
    Failed
  };

  struct Status
  {
    State state = State::Idle;
    std::string version;            // of the newer release
    std::string notes;
    std::string message;            // for the player
    uint64_t done = 0, total = 0;   // bytes
  };

  Status Get();
  bool Busy();                      // checking or downloading

  // Start in the background; ignored while busy. automatic: a problem, for
  // example no network, is not reported.
  void Check(bool automatic);
  void Download();                  // once Available

  // Stops what is running and waits for it, for a second at most as a rule
  void Cancel();

  // Puts the downloaded file in the place of the running one
  void Install();
}

#endif // __SWITCH2__
#endif // INCLUDED_UPDATER_H
