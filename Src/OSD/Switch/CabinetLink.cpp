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
 * CabinetLink.cpp
 *
 * Model3NX2 (December 2026). See CabinetLink.h.
 */

#include "CabinetLink.h"

#include <chrono>
#include <cstring>

namespace
{
  CabinetLink *s_link = nullptr;
  int s_end = 0;
}

void CabinetLink::Use(CabinetLink *link, int end)
{
  s_link = link;
  s_end = end;
}

CabinetLink *CabinetLink::Used(int *end)
{
  if (end)
    *end = s_end;
  return s_link;
}

CabinetLink::Meeting CabinetLink::Meet(int end, bool master)
{
  std::lock_guard<std::mutex> lock(m_mutex);
  End &me = m_ends[end], &other = m_ends[1 - end];
  if (me.met)
  {
    me.met = false;             // the other one came last and has seen it already
    return Meeting::Met;
  }
  if (m_closed)
    return Meeting::Waiting;
  me.waiting = true;
  me.master = master;
  if (!other.waiting)
    return Meeting::Waiting;
  if (other.master == master)
    return Meeting::SameRole;
  for (End &e : m_ends)
  {
    e.waiting = false;
    e.in = true;
    e.count = 0;
  }
  other.met = true;
  return Meeting::Met;
}

bool CabinetLink::Exchange(int end, const uint8_t *mine, uint8_t *others, size_t size)
{
  const auto from = std::chrono::steady_clock::now();
  std::unique_lock<std::mutex> lock(m_mutex);
  End &me = m_ends[end], &other = m_ends[1 - end];
  if (!me.in || !other.in || m_closed || me.count == 2)
  {
    m_together = false;
    return false;
  }
  me.frames[me.count++].assign(mine, mine + size);
  m_changed.notify_all();

  // Time that passes while the players pause does not count
  int64_t waited = 0;
  auto last = from;
  while (other.count == 0 && other.in && me.in && !m_closed && waited < kPatienceMs)
  {
    m_changed.wait_for(lock, std::chrono::milliseconds(100));
    const auto now = std::chrono::steady_clock::now();
    if (!m_paused)
      waited += std::chrono::duration_cast<std::chrono::milliseconds>(now - last).count();
    last = now;
  }
  // What it gave before it left still counts
  const bool there = other.count > 0 && !m_closed;
  if (there)
  {
    const size_t given = other.frames[0].size();
    memcpy(others, other.frames[0].data(), given < size ? given : size);
    other.frames[0].swap(other.frames[1]);
    other.count--;
    if (end == 0)
      m_frames++;
  }
  m_together = there;
  me.waitedNs += uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - from).count());
  return there;
}

void CabinetLink::Leave(int end)
{
  std::lock_guard<std::mutex> lock(m_mutex);
  End &me = m_ends[end], &other = m_ends[1 - end];
  me.waiting = me.met = me.in = false;
  if (other.met)
  {
    // It was not told that they have met, so they have not: it goes on waiting
    other.met = other.in = false;
    other.waiting = true;
  }
  m_together = false;
  m_changed.notify_all();
}

void CabinetLink::Close()
{
  std::lock_guard<std::mutex> lock(m_mutex);
  m_closed = true;
  m_together = false;
  m_changed.notify_all();
}

float CabinetLink::TakeWaited(int end)
{
  return float(m_ends[end].waitedNs.exchange(0)) / 1e6f;
}
