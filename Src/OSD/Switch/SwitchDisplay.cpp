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
 * SwitchDisplay.cpp
 *
 * Model3NX2 (December 2026). See SwitchDisplay.h.
 */

#ifdef __SWITCH2__

#include "SwitchDisplay.h"
#include "SwitchLog.h"
#include <switch.h>
#include <switch2/services/vi2.h>
#include <cstdio>

namespace SwitchDisplay
{
  namespace
  {
    enum class Mode { Unset, Dock, Steady, Fast };
    Mode s_mode = Mode::Unset;
    Result s_result = 0;
  }

  bool Docked()
  {
    return appletGetOperationMode() != AppletOperationMode_Handheld;
  }

  void Update(bool fast)
  {
    const Mode mode = Docked() ? Mode::Dock : fast ? Mode::Fast : Mode::Steady;
    if (mode == s_mode)
      return;
    NWindow *window = nwindowGetDefault();
    if (mode == Mode::Fast)
      s_result = nwindowSetFrameRates(window, 0, 0, true);    // 0: at every refresh
    else
    {
      if (s_mode == Mode::Fast)
        nwindowSetSwapInterval(window, 1);                    // withdraws the 120 Hz
      // Every window has a variable refresh rate unless it says no, and with
      // it the console's own screen runs at 120 Hz. A TV: as the system likes.
      s_result = nwindowSetVrr(window, mode == Mode::Dock);
    }
    SwitchLog("Screen: asked for %s (0x%x)", mode == Mode::Fast ? "120 Hz with a variable refresh rate" :
              mode == Mode::Steady ? "60 Hz with a fixed refresh rate" : "the TV's own rate", s_result);
    s_mode = mode;
  }

  void Stop()
  {
    if (s_mode == Mode::Fast)
      nwindowSetSwapInterval(nwindowGetDefault(), 1);
    if (s_mode == Mode::Steady)
      nwindowSetVrr(nwindowGetDefault(), true);
    s_mode = Mode::Unset;
  }

  bool Now(unsigned &hz, bool &variable)
  {
    Vi2Display *display = nullptr;
    u32 rate = 0;
    if (R_FAILED(nwindowGetVi2Display(nwindowGetDefault(), &display)) || R_FAILED(vi2QueryDisplayRefreshRate(display, &rate, &variable)))
      return false;
    hz = rate;
    return true;
  }

  void Report()
  {
    Vi2Display *display = nullptr;
    u32 hz = 0;
    bool vrr = false;
    Result rc = nwindowGetVi2Display(nwindowGetDefault(), &display);
    if (R_SUCCEEDED(rc))
      rc = vi2QueryDisplayRefreshRate(display, &hz, &vrr);
    const char *place = Docked() ? "docked" : "handheld";
    if (R_SUCCEEDED(rc))
      SwitchLog("Screen: %s, %u Hz, variable refresh rate %s", place, hz, vrr ? "on" : "off");
    else
      SwitchLog("Screen: %s, refresh rate unknown (0x%x)", place, rc);
  }
}

#endif // __SWITCH2__
