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
 * GuestScreen.h
 *
 * Model3NX2 (December 2026): shows pictures from the processor's memory on a
 * window other than the console's own: the display of the other console in a
 * GameShare session (GuestConsole.cpp).
 *
 * The window is one of libounce's nwindowCreateForDisplay(). OunceVK draws only
 * on the console's own window, and libounce's framebuffer opens a session with
 * the graphics chip of its own, which the system refuses while OunceVK has one
 * (0x200F3). So this shares OunceVK's, see GuestScreen.cpp.
 *
 * The images and how they are shown follow libounce's cpu_window.c:
 *   Copyright 2026 libounce contributors. ISC license, see GuestScreen.cpp.
 * That OunceVK's session can be shared, and how to get hold of it, was found by
 * PPSSPP for Switch 2 (XITRIX/ppsspp-nx2, Switch/GameShare/CpuRenderer.cpp):
 *   Copyright (c) 2012- PPSSPP Project, GPL version 2 or later.
 */

#ifndef INCLUDED_GUESTSCREEN_H
#define INCLUDED_GUESTSCREEN_H

#ifdef __SWITCH2__

#include <switch.h>
#include <cstdint>

class GuestScreen
{
public:
  static constexpr u32 kWidth = 1280, kHeight = 720;
  static constexpr size_t kPicture = size_t(kWidth) * kHeight * 4;

  // OpenGL must be running. On an error, Stage() tells at which step.
  Result Open(NWindow *window);
  const char *Stage() const { return m_stage; }

  // RGBA. The columns from x to x + width, both in steps of four. What lies
  // beside them comes from a picture that rarely changes, and is only copied
  // when it has: it has another number then.
  struct Picture
  {
    const uint8_t *pixels = nullptr;
    u32 x = 0, width = kWidth;
    bool flipped = false;               // the lowest line comes first
    bool dim = false;                   // half as bright, all of it
    const uint8_t *around = nullptr;    // 1280x720, the highest line first. Null: black
    u32 aroundNumber = 0;
  };
  // Waits until the display has taken an earlier picture
  Result Show(const Picture &picture);

  // Before the GameShare session ends, and before the window is closed. If it
  // fails, the display may still read the memory, which is then kept.
  Result Close();

  // Where the pixel is in the memory of an image: the layout of the graphics
  // chip, blocks of 64 bytes by 128 lines
  static u32 Offset(u32 x, u32 y);
  // pixels: the one at x in the first line. pitch: from line to line, in bytes
  static void Copy(uint8_t *image, const uint8_t *pixels, size_t pitch, u32 x, u32 width, bool flipped, bool dim);

private:
  static constexpr int kImages = 3;
  struct Image
  {
    u32 memory = 0, image = 0;
    bool reserved = false, made = false, shown = false;
    Vi2Dependency release = {};
    // What is beside the columns of a narrow picture. 0: something else
    u64 around = 0;
  };

  Result WaitRelease(const Vi2Dependency &release);
  Result FreeSlot(u8 &slot);

  Vi2Layer *m_layer = nullptr;
  NWindow *m_window = nullptr;
  GsvSync m_sync = {};
  GsvGpu m_gpu = {};
  Event *m_done = nullptr;             // the chip's worker has carried out a request
  u32 m_slot = 0;
  u8 m_client = 0;
  bool m_haveRoot = false, m_haveSync = false, m_haveGpu = false, m_haveClient = false;
  bool m_prepared = false, m_registered = false, m_presented = false, m_ready = false;
  uint8_t *m_memory = nullptr;
  u32 m_range = 0;
  Image m_images[kImages];
  int m_next = 0;
  const char *m_stage = "";
};

#endif // __SWITCH2__
#endif // INCLUDED_GUESTSCREEN_H
