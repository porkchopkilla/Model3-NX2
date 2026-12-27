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
 * RawGyro.h
 *
 * Model3NX2 (December 2026): asks the system for the readings of a gyro as they
 * are. Normally it takes what the gyro says while the controller lies still for
 * the new zero, a little differently each time, so a zero point of our own is
 * wrong again after every rest. The function has been in the system since 13.0.0
 * (EnableSixAxisSensorUnalteredPassthrough); libnx and libounce do not have it.
 */

#ifndef INCLUDED_RAWGYRO_H
#define INCLUDED_RAWGYRO_H

#ifdef __SWITCH2__

#include <switch.h>

namespace RawGyro
{
  Result Set(HidSixAxisSensorHandle handle, bool raw);
  Result Get(HidSixAxisSensorHandle handle, bool *raw);
}

#endif // __SWITCH2__
#endif // INCLUDED_RAWGYRO_H
