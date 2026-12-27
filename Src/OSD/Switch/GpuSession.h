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
 * GpuSession.h
 *
 * Model3NX2 (December 2026): OunceVK's session with the graphics chip.
 *
 * The driver opens it through libounce and keeps it to itself. The linker sends
 * three of those calls to GpuSession.cpp first (--wrap in Makefile.switch2), so
 * that we know the session and which of its slots are in use. A slot has an
 * event that tells when a request is done; the driver uses the first two.
 */

#ifndef INCLUDED_GPUSESSION_H
#define INCLUDED_GPUSESSION_H

#ifdef __SWITCH2__

#include <switch.h>
#include <switch2/services/gsv.h>

namespace GpuSession
{
  // The session and a slot of our own, for one user at a time
  Result Borrow(GsvGpu &gpu, u32 &slot, Event *&event);
  void GiveBack();
}

#endif // __SWITCH2__
#endif // INCLUDED_GPUSESSION_H
