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
 * GuestCopy.h
 *
 * Model3NX2 (December 2026): the second copy of the emulator, for the other
 * console of GameShare (see GameShare.h).
 *
 * Supermodel keeps much of its state in global variables, so one copy of it
 * can run one cabinet. Makefile.switch2 therefore links the emulator's objects
 * a second time into one object, together with GuestCopy.cpp, and hides all of
 * its names except the ones below. Those two parts of the program share the
 * system, SDL, the C++ library and the graphics driver, and nothing else.
 *
 * Only this header is used on both sides. The structures that are passed as
 * const void * are Supermodel's own; both sides are made from the same sources.
 */

#ifndef INCLUDED_GUESTCOPY_H
#define INCLUDED_GUESTCOPY_H

#ifdef __SWITCH2__

#include <cstddef>
#include <cstdint>

class CabinetLink;

extern "C"
{
  enum { kGuestWidth = 1280, kGuestHeight = 720 };

  // What the other player holds. hold: PadLayout::Hold, held: its button bits
  struct GuestPad
  {
    bool connected;
    int hold;
    uint64_t held;
    float stickX, stickY, rightX, rightY;     // -1 to 1, right and up are positive
  };

  struct GuestSetup
  {
    const void *game;                 // Game
    const void *config;               // Util::Config::Node
    const void *roms;                 // ROMSet, until guest_copy_loaded() returns
    const char *music;                // Music.xml
    CabinetLink *link;                // this copy is its end 1
    void *display;                    // EGLDisplay
    int configId;                     // EGL_CONFIG_ID of the window
    float scale3D;                    // the part of 1280x720 the 3D is drawn at
    // Called by the threads of the copy
    void (*log)(int level, const char *text);         // 0 debug, 1 information, 2 error
    // RGBA, the lowest line first: the columns of the picture from x on
    void (*picture)(const uint8_t *pixels, unsigned x, unsigned width);
  };

  enum GuestState { GuestIdle, GuestLoading, GuestReady, GuestRunning, GuestFailed, GuestStopped };

  // Memory for the recompiler, while nothing else runs yet. Null, or what is wrong.
  const char *guest_copy_prepare();
  // Starts it on threads of its own. It loads the game first.
  bool guest_copy_start(const GuestSetup *setup);
  bool guest_copy_loaded();                 // waits for that. False: it has failed.
  // The file with the settings of its cabinet: it goes on and gets ready to draw.
  // A Model 2 game sets them itself if there is no such file, and what it has
  // saved is written there at the end.
  void guest_copy_nvram(const char *file);
  void guest_copy_go();                     // and plays
  void guest_copy_pause(bool paused);
  void guest_copy_pad(const GuestPad *pad);
  // The next of its sound: 48 kHz, stereo. Silence while there is none.
  void guest_copy_sound(int16_t *samples, unsigned frames);
  int guest_copy_state();
  // Model 2: Model2Cabinet::State of its cabinet
  int guest_copy_cabinet();
  // Ends it and waits for that. Close the link first. Call it also when the
  // copy was only prepared.
  void guest_copy_stop();
}

// Where the game is in the picture of 1280x720, as SetGLGeometry() in Main.cpp
// works it out
struct GuestPlace
{
  unsigned x, y, w, h;
  unsigned edge;            // so much at each side stays black, as on the first screen
  // The columns that change. What lies beside them is always the same (SideArt),
  // so only these are read out. Four pixels lie together in the display's memory.
  unsigned from, width;
};

inline GuestPlace PlaceOfGuest(bool stretch, bool wide)
{
  float w = kGuestWidth, h = kGuestHeight;
  if (!stretch)
  {
    constexpr float ratio = 496.0f / 384.0f;
    if (h < w / ratio)
      w = h * ratio;
    if (w < h * ratio)
      h = w / ratio;
  }
  GuestPlace p = { (kGuestWidth - unsigned(w)) / 2, (kGuestHeight - unsigned(h)) / 2, unsigned(w), unsigned(h), 0, 0, kGuestWidth };
  p.edge = unsigned(float(p.h) / 384.0f * 2.0f + 0.5f);
  if (!stretch && !wide)
  {
    p.from = (p.x + p.edge + 3) / 4 * 4;
    p.width = (p.x + p.w - p.edge) / 4 * 4 - p.from;
  }
  return p;
}

#endif // __SWITCH2__
#endif // INCLUDED_GUESTCOPY_H
