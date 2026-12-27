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
 * SwitchLog.h
 *
 * Model3NX2 (December 2026): writes a line to Supermodel.log from a file that
 * includes <switch.h>, which does not go together with Supermodel's headers
 * (see SwitchPlatform.h). Implemented in SwitchProfile.cpp.
 */

#ifndef INCLUDED_SWITCHLOG_H
#define INCLUDED_SWITCHLOG_H

void SwitchLog(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

#endif // INCLUDED_SWITCHLOG_H
