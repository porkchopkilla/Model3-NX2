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
 * DockedBoost.cpp
 *
 * Model3NX2 (December 2026). See DockedBoost.h.
 */

#ifdef __SWITCH2__

#include "DockedBoost.h"
#include "SwitchLog.h"
#include <switch.h>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

namespace DockedBoost
{
  namespace
  {
    struct Clock
    {
      const char *name;
      PcvModuleId id;
      u32 limit;              // never above this, whatever the system offers
      ClkrstSession session;
      bool open;
      u32 lowest, highest;    // what the system offers
      u32 system;             // the rate the system chose
      u32 asked, got;         // ours, 0 while the system's is in use
      int changes;            // how often something else set another rate...
      int quiet;              // ...and for how many seconds nothing has
    };
    Clock s_clocks[] = {
      { "CPU", PcvModuleId_CpuBus, 1700000000u, {}, false, 0, 0, 0, 0, 0, 0, 0 },
      { "GPU", PcvModuleId_GPU,    1400000000u, {}, false, 0, 0, 0, 0, 0, 0, 0 },
    };

    constexpr float kHot = 80.0f, kCool = 70.0f;    // degrees C, of the chip
    constexpr int kGiveUp = 10;                     // changes by something else

    std::mutex s_mutex;               // everything here
    std::condition_variable s_wake;
    std::thread s_thread;
    bool s_stop = false;
    bool s_started = false;
    int s_level = Off;
    bool s_docked = false;            // where the rates below were set
    bool s_hot = false;
    bool s_tooHot = false;            // happened at all, since the last report
    bool s_haveSensor = false;        // any of these

    // The chip has sensors of its own next to the CPU and the GPU. The one on
    // the board, which older programs read, is much cooler and slower to react.
    // Their numbers are written out here: libounce has names for them only since
    // 11 December 2026 (TsDeviceCode_CpuGroup, TsDeviceCode_GpuGroup).
    constexpr u32 kCpuSensors = 0x41000401u, kGpuSensors = 0x41000402u;
    struct Sensor
    {
      const char *name;
      u32 code;
      TsSession session;
      bool open;
      float degrees, highest;         // 0: unknown
    };
    Sensor s_sensors[] = {
      { "CPU",   kCpuSensors,                   {}, false, 0.0f, 0.0f },
      { "GPU",   kGpuSensors,                   {}, false, 0.0f, 0.0f },
      { "board", TsDeviceCode_LocationExternal, {}, false, 0.0f, 0.0f },
    };

    // The hottest of them, 0 if none answers
    float ReadSensors()
    {
      float hottest = 0.0f;
      for (Sensor &s : s_sensors)
      {
        float degrees = 0.0f;
        if (!s.open || R_FAILED(tsSessionGetTemperature(&s.session, &degrees)) || !(degrees > 0.0f && degrees < 150.0f))
          degrees = 0.0f;
        s.degrees = degrees;
        s.highest = std::max(s.highest, degrees);
        hottest = std::max(hottest, degrees);
      }
      return hottest;
    }

    bool OpenClock(Clock &c)
    {
      Result rc = clkrstOpenSession(&c.session, c.id, 3);
      if (R_FAILED(rc))
      {
        SwitchLog("Boost: no access to the %s clock (0x%x)", c.name, rc);
        return false;
      }
      u32 rates[32] = {};
      PcvClockRatesListType type = PcvClockRatesListType_Invalid;
      s32 count = 0;
      rc = clkrstGetPossibleClockRates(&c.session, rates, 32, &type, &count);
      if (R_FAILED(rc) || count < 1)
      {
        SwitchLog("Boost: the system does not say which %s rates it has (0x%x)", c.name, rc);
        clkrstCloseSession(&c.session);
        return false;
      }
      // A list, or the two ends of a range: the ends are what matters, since
      // the system goes to the nearest rate it has.
      count = std::min(count, 32);
      c.lowest = *std::min_element(rates, rates + count);
      c.highest = std::min(*std::max_element(rates, rates + count), c.limit);
      c.system = c.asked = c.got = 0;
      c.changes = c.quiet = 0;
      return true;
    }

    // Whether a rate is the one set here (it can be rounded in between)
    bool IsOurs(const Clock &c, u32 hz)
    {
      auto near = [hz](u32 other) { return (hz > other ? hz - other : other - hz) < 15000000u; };
      return near(c.got) || near(c.asked);
    }

    void Release(Clock &c)
    {
      if (!c.asked)
        return;
      // If the system has moved on by itself (the dock), its rate stays
      u32 now = 0;
      if (R_SUCCEEDED(clkrstGetClockRate(&c.session, &now)) && IsOurs(c, now) && c.system)
        clkrstSetClockRate(&c.session, c.system);
      c.asked = c.got = 0;
    }

    // The rate to hold, 0 for the system's
    u32 Want(const Clock &c)
    {
      if (!s_docked || s_level == Off || c.system >= c.highest)
        return 0;
      // Without a thermometer, not all the way
      const u32 room = c.highest - c.system;
      return c.system + (s_level == High && s_haveSensor ? room : room / 2);
    }

    void Hold(Clock &c, bool boost)
    {
      if (!c.open || c.changes >= kGiveUp)
        return;
      if (!boost)
      {
        Release(c);
        return;
      }
      u32 now = 0;
      if (R_FAILED(clkrstGetClockRate(&c.session, &now)) || !now)
        return;
      if (!c.asked)
        c.system = now;
      else if (IsOurs(c, now))
      {
        if (++c.quiet >= 30)
          c.changes = 0;
        return;
      }
      else
      {
        // Set by the system since, or by another program that holds the clocks
        c.system = now;
        c.quiet = 0;
        if (++c.changes >= kGiveUp)
        {
          SwitchLog("Boost: something else keeps changing the %s clock; left alone from here on", c.name);
          c.asked = c.got = 0;
          return;
        }
      }
      const u32 want = Want(c);
      if (!want)
      {
        c.asked = c.got = 0;
        return;                                     // already there, or not here
      }
      const Result rc = clkrstSetClockRate(&c.session, want);
      if (R_FAILED(rc))
      {
        SwitchLog("Boost: the system refused %u MHz for the %s (0x%x)", want / 1000000, c.name, rc);
        c.asked = c.got = 0;
        c.changes = kGiveUp;
        return;
      }
      u32 got = 0;
      clkrstGetClockRate(&c.session, &got);
      if (!c.asked)
        SwitchLog("Boost: %s from %u to %u MHz (asked for %u)", c.name, c.system / 1000000, got / 1000000, want / 1000000);
      c.asked = want;
      c.got = got;
    }

    /*
     * What the processor really does, in MHz. The rate the system reports is
     * not the whole truth: with the graphics chip at 1007 MHz in handheld mode
     * (a setting of 0.4.x and 0.5.0) it went on reporting 1100 MHz, while
     * everything took twice as long. So a chain of additions is timed, each of
     * which takes one cycle. The best of a few, as other threads get in between.
     */
    float RealSpeed()
    {
      constexpr u64 kRounds = 20000, kPerRound = 8;
      float best = 0.0f;
      for (int i = 0; i < 6; i++)
      {
        u64 rounds = kRounds, x = 0;
        const u64 began = armGetSystemTick();
        __asm__ __volatile__(
          "1: add %1, %1, #1\n add %1, %1, #1\n add %1, %1, #1\n add %1, %1, #1\n"
          "   add %1, %1, #1\n add %1, %1, #1\n add %1, %1, #1\n add %1, %1, #1\n"
          "   subs %0, %0, #1\n b.ne 1b" : "+r"(rounds), "+r"(x) : : "cc");
        const u64 ns = armTicksToNs(armGetSystemTick() - began);
        if (ns)
          best = std::max(best, float(double(kRounds * kPerRound) * 1000.0 / double(ns)));
      }
      return best;
    }

    float s_before = 0.0f;            // in the dock, with the system's clocks
    float s_real = 0.0f;              // the last one measured
    int s_check = 0;                  // seconds until the boost is checked, 0: it was

    // A few seconds after the clocks were raised: is it faster, then?
    void Check()
    {
      if (s_check == 0 || --s_check > 0)
        return;
      s_real = RealSpeed();
      if (s_before <= 0.0f || s_real >= s_before * 0.95f)
      {
        SwitchLog("Boost: the processor really does %.0f MHz, %.0f before", s_real, s_before);
        return;
      }
      SwitchLog("Boost: the processor really does %.0f MHz, %.0f before: slower, so %s", s_real, s_before, s_level == High ? "medium instead of high" : "no boost");
      for (Clock &c : s_clocks)
        if (c.open)
          Release(c);
      s_level = s_level == High ? Medium : Off;
      s_check = s_level == Off ? 0 : 4;
    }

    void Watch()
    {
      std::unique_lock<std::mutex> lock(s_mutex);
      while (!s_stop)
      {
        if (s_haveSensor)
        {
          const float degrees = ReadSensors();
          const bool ok = degrees > 0.0f;
          if (ok && !s_hot && degrees >= kHot)
          {
            s_hot = s_tooHot = true;
            SwitchLog("Boost: %.0f degrees; the system's clocks until it is cooler", degrees);
          }
          else if (ok && s_hot && degrees <= kCool)
            s_hot = false;
        }
        const bool docked = appletGetOperationMode() == AppletOperationMode_Console;
        if (docked != s_docked)
        {
          for (Clock &c : s_clocks)
          {
            if (!c.open)
              continue;
            // Into the dock, the system sets its own rate, which may be the very
            // one held here: nothing to put back
            if (docked)
              c.asked = c.got = 0;
            else
              Release(c);
            c.changes = c.quiet = 0;
          }
          s_docked = docked;
          s_before = 0.0f;
        }
        const bool wanted = docked && s_level != Off && !s_hot;
        if (wanted && s_before == 0.0f)
        {
          s_before = RealSpeed();
          s_check = 4;
        }
        for (Clock &c : s_clocks)
          Hold(c, wanted);
        if (wanted)
          Check();
        s_wake.wait_for(lock, std::chrono::seconds(1));
      }
      for (Clock &c : s_clocks)
        if (c.open)
          Release(c);
    }
  }

  void Start(int level)
  {
    if (level <= Off || s_thread.joinable())
      return;
    // Only services that exist on the console: kaiHEN waits for others forever
    const Result rc = clkrstInitialize();
    if (R_FAILED(rc))
    {
      SwitchLog("Boost: not available (0x%x)", rc);
      return;
    }
    s_level = level;
    s_before = s_real = 0.0f;
    s_check = 0;
    s_docked = appletGetOperationMode() == AppletOperationMode_Console;
    s_started = true;
    s_stop = s_hot = s_tooHot = false;
    s_haveSensor = false;
    if (R_SUCCEEDED(tsInitialize()))
    {
      for (Sensor &s : s_sensors)
      {
        const Result opened = tsOpenSession(&s.session, s.code);
        s.open = R_SUCCEEDED(opened);
        s.degrees = s.highest = 0.0f;
        s_haveSensor |= s.open;
        if (!s.open)
          SwitchLog("Boost: no %s temperature (0x%x)", s.name, opened);
      }
      if (!s_haveSensor)
        tsExit();
    }
    bool any = false;
    for (Clock &c : s_clocks)
    {
      c.open = OpenClock(c);
      any |= c.open;
      if (c.open)
        SwitchLog("Boost: the system offers %u to %u MHz for the %s", c.lowest / 1000000, c.highest / 1000000, c.name);
    }
    if (!s_haveSensor)
      SwitchLog("Boost: the temperature cannot be read; medium at most");
    if (any)
      s_thread = std::thread(Watch);
    else
      Stop();
  }

  void Stop()
  {
    if (s_thread.joinable())
    {
      {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_stop = true;
      }
      s_wake.notify_all();
      s_thread.join();
      SwitchLog("Boost: the system's clocks are back");
    }
    else if (!s_started)
      return;
    s_started = false;
    for (Clock &c : s_clocks)
    {
      if (c.open)
        clkrstCloseSession(&c.session);
      c.open = false;
    }
    if (s_haveSensor)
    {
      for (Sensor &s : s_sensors)
      {
        if (s.open)
          tsSessionClose(&s.session);
        s.open = false;
      }
      tsExit();
    }
    s_haveSensor = false;
    clkrstExit();
    s_level = Off;
  }

  void Report()
  {
    if (!s_thread.joinable())
      return;
    std::lock_guard<std::mutex> lock(s_mutex);
    u32 mhz[2] = {};
    for (int i = 0; i < 2; i++)
    {
      if (s_clocks[i].open)
        clkrstGetClockRate(&s_clocks[i].session, &mhz[i]);
      mhz[i] /= 1000000;
    }
    SwitchLog("Clocks: CPU %u MHz%s, GPU %u MHz%s; degrees now (highest): CPU %.0f (%.0f), GPU %.0f (%.0f), board %.0f (%.0f)%s",
              mhz[0], s_clocks[0].asked ? " (boost)" : "", mhz[1], s_clocks[1].asked ? " (boost)" : "",
              s_sensors[0].degrees, s_sensors[0].highest, s_sensors[1].degrees, s_sensors[1].highest,
              s_sensors[2].degrees, s_sensors[2].highest, s_tooHot ? "; was too hot" : "");
    s_tooHot = s_hot;
  }
}

#endif // __SWITCH2__
