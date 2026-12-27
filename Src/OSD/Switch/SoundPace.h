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
 * SoundPace.h
 *
 * Model3NX2 (December 2026). How much sound the other console of GameShare is
 * to get now (GuestConsole.cpp).
 *
 * The clock decides, not the system's queue: the system takes sound out of that
 * queue as soon as it is in there, and would take ten times as much as it plays.
 */
#ifndef INCLUDED_SOUNDPACE_H
#define INCLUDED_SOUNDPACE_H

#include <algorithm>
#include <cstdint>

class SoundPace
{
public:
  static constexpr unsigned kRate = 48000;
  static constexpr unsigned kLead = kRate * 30 / 1000;    // lies ready at the other end
  static constexpr unsigned kLate = kRate / 10;           // more than that is not caught up with
  static constexpr unsigned kMost = kRate / 10;           // in the system's queue

  // Frames to send now. filled: those that are in the system's queue
  unsigned Due(uint64_t ns, unsigned filled, unsigned capacity)
  {
    if (!m_on)
      Begin(ns, 0);
    // The other console plays slower than the clock runs: lets it get on
    if (filled >= std::min(kMost, std::max(capacity * 3 / 4, 1u)))
    {
      Begin(ns, kLead);
      m_held++;
      return 0;
    }
    int64_t due = Wanted(ns);
    if (due > int64_t(kLead + kLate))
    {
      Begin(ns, 0);                       // held up for long: what was missed stays out
      m_skipped++;
      due = Wanted(ns);
    }
    return unsigned(std::max<int64_t>(due, 0));
  }

  void Sent(unsigned frames) { m_sent += frames; }
  void Stop() { m_on = false; }

  // Since the last time, for the log
  unsigned TakeHeld() { return Take(m_held); }
  unsigned TakeSkipped() { return Take(m_skipped); }

private:
  void Begin(uint64_t ns, unsigned sent)
  {
    m_on = true;
    m_from = ns;
    m_sent = sent;
  }

  int64_t Wanted(uint64_t ns) const
  {
    return int64_t((ns - m_from) / 1000 * kRate / 1000000) + kLead - int64_t(m_sent);
  }

  static unsigned Take(unsigned &count)
  {
    const unsigned now = count;
    count = 0;
    return now;
  }

  bool m_on = false;
  uint64_t m_from = 0;
  uint64_t m_sent = 0;
  unsigned m_held = 0, m_skipped = 0;
};

#endif // INCLUDED_SOUNDPACE_H
