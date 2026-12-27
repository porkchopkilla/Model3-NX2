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
 * RawGyro.cpp
 *
 * Model3NX2 (December 2026). See RawGyro.h. The commands of the hid service are
 * described on switchbrew.org (HID services).
 */

#ifdef __SWITCH2__

#include "RawGyro.h"

namespace RawGyro
{
  Result Set(HidSixAxisSensorHandle handle, bool raw)
  {
    const struct
    {
      u8 on;
      u8 pad[3];
      u32 handle;
      u64 aruid;
    } in = { u8(raw ? 1 : 0), { 0, 0, 0 }, handle.type_value, appletGetAppletResourceUserId() };
    return serviceDispatchIn(hidGetServiceSession(), 84, in, .in_send_pid = true);
  }

  Result Get(HidSixAxisSensorHandle handle, bool *raw)
  {
    const struct
    {
      u32 handle;
      u32 pad;
      u64 aruid;
    } in = { handle.type_value, 0, appletGetAppletResourceUserId() };
    u8 out = 0;
    const Result rc = serviceDispatchInOut(hidGetServiceSession(), 85, in, out, .in_send_pid = true);
    *raw = R_SUCCEEDED(rc) && (out & 1);
    return rc;
  }
}

#endif // __SWITCH2__
