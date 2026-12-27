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
 * AimConfig.h
 *
 * Model3NX2 (December 2026): reads the aim settings of Supermodel.ini.
 */

#ifndef INCLUDED_AIMCONFIG_H
#define INCLUDED_AIMCONFIG_H

#ifdef __SWITCH2__

#include "GamePresets.h"
#include "SwitchAim.h"
#include "Util/NewConfig.h"
#include <algorithm>
#include <cstdio>
#include <string>

inline SwitchAim::Settings ReadAimSettings(const Util::Config::Node &config)
{
  auto percent = [&](const char *key) {
    return float(std::clamp(config[key].ValueAsDefault<int>(100), 5, 1000)) / 100.0f;
  };
  SwitchAim::Settings s;
  s.source[0] = config["AimSourceP1"].ValueAsDefault<int>(SwitchAim::Stick);
  s.source[1] = config["AimSourceP2"].ValueAsDefault<int>(SwitchAim::Stick);
  s.gyroSensitivity = percent("GyroSensitivity");
  s.handheldSensitivity = percent("GyroSensitivityHandheld");
  s.mouseSensitivity = percent("MouseSensitivity");
  s.gyroInvertX = config["GyroInvertX"].ValueAsDefault<bool>(false);
  s.gyroInvertY = config["GyroInvertY"].ValueAsDefault<bool>(false);
  for (int i = 0; i < SwitchAim::kSensors; i++)
  {
    s.zero[i] = SwitchAim::ReadZero(config[SwitchAim::ZeroKey(i)].ValueAsDefault<std::string>("none"));
  }
  return s;
}

// The same with what gun games use, for trying it outside of a game
inline SwitchAim::Settings ReadGunAimSettings(const Util::Config::Node &config)
{
  SwitchAim::Settings s = ReadAimSettings(config);
  for (int p = 0; p < 2; p++)
    s.source[p] = config[GamePresets::AimKey(config, p)].ValueAsDefault<int>(SwitchAim::Gyro);
  return s;
}

#endif // __SWITCH2__
#endif // INCLUDED_AIMCONFIG_H
