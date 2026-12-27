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
 * DynamicScale.h
 *
 * Model3NX2 (December 2026): lowers the resolution of the 3D picture while the
 * graphics chip cannot keep up (an explosion over the whole screen) and brings
 * it back afterwards. The 2D layers keep their resolution. This part decides,
 * from the time the chip took for each frame; New3D draws at the size.
 */

#ifndef INCLUDED_DYNAMICSCALE_H
#define INCLUDED_DYNAMICSCALE_H

#include <algorithm>
#include <cmath>

class DynamicScale
{
public:
  // minPercent: the lowest scale, 100 for off. frameMs: the time one frame has.
  // lines: the height at full resolution. A frame that would be late even at
  // the lowest scale may go below it, but never under what the arcade board
  // has (384 lines): a softer picture for a moment instead of a stutter.
  void Configure(int minPercent, float frameMs, int lines = 0)
  {
    m_lowest = 0;
    while (m_lowest + 1 < kSteps && Scale(m_lowest + 1) * 100.0f >= float(minPercent) - 0.5f)
      m_lowest++;
    m_bottom = m_lowest;
    while (m_lowest > 0 && m_bottom + 1 < kSteps && Scale(m_bottom + 1) * float(lines) >= 383.5f)
      m_bottom++;
    m_frameMs = frameMs;
    m_step = 0;
    m_easy = 0;
  }

  // Always this scale, whatever the times are (the second console of GameShare)
  void Fix(float scale) { m_fixed = scale; }

  bool On() const { return m_lowest > 0 || m_fixed > 0.0f; }
  bool Fixed() const { return m_fixed > 0.0f; }
  float Current() const { return m_fixed > 0.0f ? m_fixed : Scale(m_step); }

  // One measured frame: the whole of it, the part that depends on the scale,
  // and the scale it was drawn at (results come a few frames late).
  void Frame(float totalMs, float scaledMs, float scale)
  {
    if (m_lowest == 0 || m_fixed > 0.0f || !(totalMs > 0.0f) || totalMs > 1000.0f)
      return;
    const float fixedMs = std::max(0.0f, totalMs - scaledMs);
    const float fullMs = scaledMs / (scale * scale);        // at the full resolution
    auto expected = [&](int step) { return fixedMs + fullMs * Scale(step) * Scale(step); };

    if (expected(m_step) > kTooMuch * m_frameMs)
    {
      // Straight to a size that fits: the frames in between would all be late
      while (m_step < m_lowest && expected(m_step) > kFits * m_frameMs)
        m_step++;
      while (m_step >= m_lowest && m_step < m_bottom && expected(m_step) > kTooMuch * m_frameMs)
        m_step++;
      m_easy = 0;
      return;
    }
    // Back one step at a time, once every frame for a while would have fitted
    if (m_step > 0 && expected(m_step - 1) < (m_step > m_lowest ? kJustFits : kFits) * m_frameMs)
    {
      if (++m_easy >= kEasyFrames)
      {
        m_step--;
        m_easy = kEasyFrames - kNextStep;
      }
    }
    else
      m_easy = 0;
  }

private:
  static constexpr int kSteps = 8;
  static constexpr float kTooMuch = 0.90f;      // of the frame's time
  static constexpr float kFits = 0.78f;
  static constexpr float kJustFits = 0.84f;     // back to the lowest scale the player chose
  static constexpr int kEasyFrames = 45;
  static constexpr int kNextStep = 12;

  static float Scale(int step)
  {
    static const float scales[kSteps] = { 1.0f, 0.875f, 0.75f, 0.6667f, 0.5833f, 0.5f, 0.4167f, 0.3556f };
    return scales[step];
  }

  int m_lowest = 0;     // step of the scale the player chose
  int m_bottom = 0;     // and of the one for scenes that are too much even then
  int m_step = 0;
  int m_easy = 0;
  float m_frameMs = 1000.0f / 60.0f;
  float m_fixed = 0.0f;
};

#endif // INCLUDED_DYNAMICSCALE_H
