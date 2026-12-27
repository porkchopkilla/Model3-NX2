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
 * GuestScreen.cpp
 *
 * Model3NX2 (December 2026). See GuestScreen.h, also for whose work this
 * builds on. The license of libounce, whose cpu_window.c the second part
 * follows:
 *
 * Copyright 2017-2018 libnx Authors
 * Copyright 2026 libounce contributors
 *
 * Permission to use, copy, modify, and/or distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies.
 *
 * THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES WITH
 * REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF MERCHANTABILITY
 * AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY SPECIAL, DIRECT,
 * INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES WHATSOEVER RESULTING FROM
 * LOSS OF USE, DATA OR PROFITS, WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR
 * OTHER TORTIOUS ACTION, ARISING OUT OF OR IN CONNECTION WITH THE USE OR
 * PERFORMANCE OF THIS SOFTWARE.
 */

#ifdef __SWITCH2__

#include "GuestScreen.h"
#include "GpuSession.h"

#include <switch2/kernel/svc.h>
#include <switch2/services/gsv.h>
#include <switch2/services/vi2.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

/******************************************************************************
 The images
******************************************************************************/

namespace
{
  constexpr u32 kPitch = GuestScreen::kWidth * 4;
  constexpr u32 kBlockWidth = 64, kGobLines = 8, kGobSize = 512, kBlockLog2 = 7, kBlockLines = 1u << kBlockLog2;
  constexpr u32 kBlockSize = kGobSize * (kBlockLines / kGobLines);
  constexpr u32 kImageSize = kPitch * ((GuestScreen::kHeight + kBlockLines - 1) / kBlockLines * kBlockLines);
  constexpr u32 kFormatRgba8 = 1, kLayoutTuring = 1, kDisplayMemory = 3;
  constexpr u64 kClientName = 0x003258334c444f4dull;    // "MODL3X2"
  constexpr u32 kPrepare = 0x20;                        // memory attribute the worker asks for
  constexpr size_t kAlign = 0x10000;
  constexpr u64 kLimitNs = 2000000000ull;

  // What a present gives back: a counter and the value it has to reach
  u32 Token(const Vi2Dependency &d) { u32 v; memcpy(&v, d.data, sizeof(v)); return v; }
  u64 Threshold(const Vi2Dependency &d) { u64 v; memcpy(&v, d.data + 8, sizeof(v)); return v; }
  bool Empty(const Vi2Dependency &d) { return !Token(d) && !d.data[4] && !Threshold(d); }

  Result Bad() { return MAKERESULT(Module_Libnx, LibnxError_BadInput); }
}

u32 GuestScreen::Offset(u32 x, u32 y)
{
  const u32 b = x * 4, gx = b % kBlockWidth, gy = y % kGobLines;
  const u32 block = (y / kBlockLines) * (kPitch / kBlockWidth) + b / kBlockWidth;
  return block * kBlockSize + (y % kBlockLines) / kGobLines * kGobSize +
         gx / 32 * 256 + gy / 4 * 128 + gx % 32 / 16 * 64 + gy % 4 * 16 + gx % 16;
}

// Four pixels at a time: they lie next to each other in both
void GuestScreen::Copy(uint8_t *image, const uint8_t *pixels, size_t pitch, u32 x, u32 width, bool flipped, bool dim)
{
  constexpr u64 opaque = 0xFF000000FF000000ull, half = 0x007F7F7F007F7F7Full;
  constexpr u32 inBlock[4] = { 0, 64, 256, 320 };
  const u32 first = x / 4, end = (x + width) / 4;         // in fours
  for (u32 y = 0; y < kHeight; y++)
  {
    const uint8_t *from = pixels + size_t(flipped ? kHeight - 1 - y : y) * pitch;
    uint8_t *to = image + Offset(0, y) + size_t(first / 4) * kBlockSize;
    for (u32 at = first; at < end; to += kBlockSize)
    {
      const u32 stop = end - at / 4 * 4 < 4 ? end % 4 : 4;
      for (u32 part = at % 4; part < stop; part++, at++, from += 16)
      {
        u64 v[2];
        memcpy(v, from, sizeof(v));
        if (dim)
        {
          v[0] = v[0] >> 1 & half;
          v[1] = v[1] >> 1 & half;
        }
        v[0] |= opaque;
        v[1] |= opaque;
        memcpy(to + inBlock[part], v, sizeof(v));
      }
    }
  }
}

Result GuestScreen::WaitRelease(const Vi2Dependency &release)
{
  if (Empty(release))
    return 0;
  const u64 from = armGetSystemTick();
  for (;;)
  {
    u64 counter = 0;
    u8 mode = 0;
    const Result rc = gsvSyncReadCounter(&m_sync, ~Token(release), &counter, &mode);
    if (R_FAILED(rc))
      return rc;
    if (mode != 1)
      return Bad();
    if (counter >= Threshold(release))
      return 0;
    if (armTicksToNs(armGetSystemTick() - from) > kLimitNs)
      return KERNELRESULT(TimedOut);
    svcSleepThread(1000000);
  }
}

Result GuestScreen::FreeSlot(u8 &slot)
{
  const u64 from = armGetSystemTick();
  vi2WaitLayerAvailability(m_layer, 0);
  for (;;)
  {
    u64 available = 0;
    const Result rc = vi2GetLayerAvailability(m_layer, &available);
    if (R_FAILED(rc))
      return rc;
    if (available)
    {
      slot = u8(__builtin_ctzll(available));
      return 0;
    }
    if (armTicksToNs(armGetSystemTick() - from) > kLimitNs)
      return KERNELRESULT(TimedOut);
    vi2WaitLayerAvailability(m_layer, 100000000);
  }
}

Result GuestScreen::Open(NWindow *window)
{
  const auto step = [this](const char *stage, Result rc) {
    m_stage = stage;
    return rc;
  };
  Result rc = step("the window's layer", nwindowGetVi2Layer(window, &m_layer));
  if (R_FAILED(rc))
    return rc;
  m_window = window;
  if (R_FAILED(rc = step("the graphics service", gsvInitialize())))
    return rc;
  m_haveRoot = true;
  if (R_FAILED(rc = step("the counters", gsvOpenSync(&m_sync))))
    return rc;
  m_haveSync = true;
  if (R_FAILED(rc = step("the driver's session", GpuSession::Borrow(m_gpu, m_slot, m_done))))
    return rc;
  m_haveGpu = true;
  if (R_FAILED(rc = step("a client", gsvGpuRegisterClient(&m_gpu, kClientName, &m_client))))
    return rc;
  m_haveClient = true;

  GsvImageLayout layout;
  gsvMakeImageLayout(&layout, kWidth, kHeight, kBlockLog2, kPitch / kBlockWidth, kFormatRgba8, kLayoutTuring, 0);
  u64 size = 0;
  if (R_FAILED(rc = step("the image layout", gsvGetImageSize(&layout, &size))))
    return rc;
  if (size != kImageSize)
    return step("the image size", Bad());

  constexpr size_t all = size_t(kImageSize) * kImages;
  static_assert(all % kAlign == 0, "the images fill whole pages");
  m_memory = static_cast<uint8_t *>(aligned_alloc(kAlign, all));
  if (!m_memory)
    return step("memory", MAKERESULT(Module_Libnx, LibnxError_OutOfMemory));
  memset(m_memory, 0, all);
  if (R_FAILED(rc = step("preparing the memory", svcUnknown80(m_memory, all, kPrepare, kPrepare))))
    return rc;
  m_prepared = true;
  rc = gsvGpuRegisterMemory(&m_gpu, uintptr_t(m_memory), all, m_client, &m_range);
  if (R_SUCCEEDED(rc) && !m_range)
    rc = Bad();
  if (R_FAILED(rc = step("registering the memory", rc)))
    return rc;
  m_registered = true;

  for (int i = 0; i < kImages; i++)
  {
    Image &image = m_images[i];
    const u64 offset = u64(i) * kImageSize;
    if (R_FAILED(rc = step("reserving an image", gsvReserveImageMemory(kDisplayMemory, kImageSize, &image.memory))))
      return rc;
    image.reserved = true;
    if (R_FAILED(rc = step("an image's memory", gsvRegisterImageMemory(image.memory, uintptr_t(m_memory) + offset, kImageSize, m_range, offset))))
      return rc;
    if (R_FAILED(rc = step("making an image", gsvCreateImage(&layout, image.memory, &image.image))))
      return rc;
    image.made = true;
    if (R_FAILED(rc = step("an image for the display", gsvCreateDisplayAlias(image.image, 1))))
      return rc;
    image.shown = true;
  }
  m_ready = true;
  m_stage = "";
  return 0;
}

Result GuestScreen::Show(const Picture &picture)
{
  const u32 right = picture.x + picture.width;
  if (!picture.pixels || (picture.x | picture.width) % 4 || !picture.width || right > kWidth)
    return Bad();
  if (!m_ready)
    return MAKERESULT(Module_Libnx, LibnxError_NotInitialized);
  Image &image = m_images[m_next];
  m_stage = "waiting for the display";
  Result rc = WaitRelease(image.release);
  if (R_FAILED(rc))
    return rc;
  uint8_t *memory = m_memory + size_t(m_next) * kImageSize;
  const u64 around = picture.width == kWidth ? 0 : u64(picture.aroundNumber) << 32 | picture.x << 16 | picture.width << 1 | u32(picture.dim) | 1ull << 63;
  const bool all = !around || image.around != around;
  if (around && all)
  {
    static const uint8_t black[kPitch] = {};
    const uint8_t *const from = picture.around ? picture.around : black;
    const size_t pitch = picture.around ? kPitch : 0;
    Copy(memory, from, pitch, 0, picture.x, false, picture.dim);
    Copy(memory, from + size_t(right) * 4, pitch, right, kWidth - right, false, picture.dim);
  }
  image.around = around;
  Copy(memory, picture.pixels, size_t(picture.width) * 4, picture.x, picture.width, picture.flipped, picture.dim);
  if (all)
    armDCacheFlush(memory, kImageSize);
  else
  {
    // The blocks of the columns lie next to each other, for 128 lines at a time
    constexpr size_t row = size_t(kPitch / kBlockWidth) * kBlockSize;
    const size_t begin = size_t(picture.x * 4 / kBlockWidth) * kBlockSize, end = size_t((right * 4 + kBlockWidth - 1) / kBlockWidth) * kBlockSize;
    for (size_t at = 0; at < kImageSize; at += row)
      armDCacheFlush(memory + at + begin, end - begin);
  }

  u8 slot = 0;
  m_stage = "waiting for the layer";
  if (R_FAILED(rc = FreeSlot(slot)))
    return rc;
  Vi2PresentOptions options;
  vi2MakeBasicPresentOptions(&options, kWidth, kHeight, armGetSystemTick());
  nwindowGetPresentInterval(m_window, &options.interval_numerator, &options.interval_denominator);
  const Vi2Dependency producer = {};    // nothing of the graphics chip to wait for
  u64 available = 0;
  m_stage = "showing the image";
  m_presented = true;
  rc = vi2PresentLayer(m_layer, slot, image.image, &options, &producer, &available, &image.release);
  if (R_SUCCEEDED(rc) && image.release.data[4] != 1)
    rc = Bad();
  if (R_FAILED(rc))
    return rc;
  m_next = (m_next + 1) % kImages;
  m_stage = "";
  return 0;
}

Result GuestScreen::Close()
{
  m_ready = false;
  if (m_presented)
  {
    // An empty present takes the last image off the display
    u8 slot = 0;
    m_stage = "waiting for the layer";
    Result rc = FreeSlot(slot);
    if (R_FAILED(rc))
      return rc;
    Vi2PresentOptions options;
    vi2MakeBasicPresentOptions(&options, kWidth, kHeight, armGetSystemTick());
    options.flags &= ~u64(1);
    u64 available = 0;
    Vi2Dependency release = {};
    m_stage = "taking the image off the display";
    rc = vi2UnregisterLayerImage(m_layer, slot, &options, &available, &release);
    if (R_SUCCEEDED(rc) && !Empty(release))
      rc = Bad();
    if (R_FAILED(rc))
      return rc;
    m_presented = false;
  }
  m_stage = "waiting for the display";
  for (Image &image : m_images)
  {
    const Result rc = WaitRelease(image.release);
    if (R_FAILED(rc))
      return rc;
    image.release = {};
  }
  for (Image &image : m_images)
  {
    if (image.shown)
      gsvDestroyDisplayAlias(image.image);
    if (image.made)
      gsvDestroyImage(image.image);
    if (image.reserved)
      gsvReleaseImageMemory(image.memory);
    image = Image();
  }
  if (m_registered)
  {
    // The event may still be set from the last time, or never have been
    m_stage = "taking back the memory";
    Result rc = eventClear(m_done);
    if (R_VALUE(rc) == KERNELRESULT(InvalidState))
      rc = 0;
    if (R_SUCCEEDED(rc))
      rc = gsvGpuUnregisterMemory(&m_gpu, m_range, m_slot);
    if (R_SUCCEEDED(rc))
      rc = eventWait(m_done, kLimitNs);
    if (R_FAILED(rc))
      return rc;                        // the memory stays as it is, for good
    m_registered = false;
  }
  if (m_prepared)
  {
    const Result rc = svcUnknown80(m_memory, size_t(kImageSize) * kImages, kPrepare, 0);
    if (R_FAILED(rc))
      return rc;
    m_prepared = false;
  }
  free(m_memory);
  m_memory = nullptr;
  // Not worth keeping everything else for: the client goes with the driver's
  // session at the latest
  Result client = 0;
  if (m_haveClient)
    client = gsvGpuReleaseClient(&m_gpu, m_client);
  if (R_FAILED(client))
    fprintf(stderr, "GameShare: the graphics chip's client was not released (0x%x)\n", client);
  if (m_haveGpu)
    GpuSession::GiveBack();
  if (m_haveSync)
    gsvSyncClose(&m_sync);
  if (m_haveRoot)
    gsvExit();
  m_haveClient = m_haveGpu = m_haveSync = m_haveRoot = false;
  m_layer = nullptr;
  m_stage = "";
  return 0;
}

#endif // __SWITCH2__
