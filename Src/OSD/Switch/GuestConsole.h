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
 * GuestConsole.h
 *
 * Model3NX2 (December 2026): the other console of a GameShare session: its
 * screen, its sound and its controls. It runs nothing of ours; the system
 * streams to it what this console makes. Uses libounce's gameshare.h.
 *
 * Includes no console headers (see SwitchPlatform.h). The picture and the
 * sound come from any thread; the rest is for the main thread.
 */

#ifndef INCLUDED_GUESTCONSOLE_H
#define INCLUDED_GUESTCONSOLE_H

#ifdef __SWITCH2__

#include "GuestCopy.h"
#include <cstdint>
#include <string>
#include <vector>

namespace GuestConsole
{
  // NoWireless: failed, and the player can do something about it
  enum class Outcome { Joined, Cancelled, Failed, NoWireless };

  struct Callbacks
  {
    void (*log)(const char *text, bool error);
    void (*pad)(const GuestPad *pad);                     // several times per frame
    void (*sound)(int16_t *samples, unsigned frames);     // 48 kHz, stereo
  };

  // The libounce this was built with knows GameShare
  bool Supported();

  // Shows the system's screen that waits for other consoles, and returns when
  // one has joined or the player gives up. OpenGL must be running. problem: for
  // the player, if it failed. Call Close() in any case.
  Outcome Invite(const Callbacks &callbacks, std::string &problem);

  // What the other console shows from now on: 720 lines of RGBA, the columns from
  // x to x + width out of 1280, in steps of four. flipped: the lowest line first
  void Picture(const uint8_t *pixels, unsigned x, unsigned width, bool flipped);
  // What is beside the columns of a narrower picture: 1280x720 RGBA, the highest
  // line first. Empty: black.
  void Around(std::vector<uint8_t> picture);
  void Dim(bool dim);                 // paused: the picture gets darker

  bool Connected();
  std::string Name();                 // of the other player, may be empty

  // Ends the session. Nothing may call Picture() any more. False if the system
  // kept something: then the program is better closed from the HOME Menu.
  bool Close();
}

#endif // __SWITCH2__
#endif // INCLUDED_GUESTCONSOLE_H
