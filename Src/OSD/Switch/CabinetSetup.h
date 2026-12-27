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
 * CabinetSetup.h
 *
 * Model3NX2 (December 2026): prepares a game's NVRAM file as an arcade
 * operator would in its test menu. Without that, linked racing games stop at
 * a network board error, Star Wars Trilogy waits for a force feedback stick
 * and gun games ignore the aim.
 *
 * The settings, calibration values, checksums and starting EEPROM contents are
 * those of the Libretro-Supermodel core, in OSD/libretro/LibretroNvramSettings.h
 * and InitialNvramTemplates.h. This only applies them to a .nv file.
 */

#ifndef INCLUDED_CABINETSETUP_H
#define INCLUDED_CABINETSETUP_H

#include "OSD/libretro/InitialNvramTemplates.h"
#include "OSD/libretro/LibretroNvramSettings.h"

#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

namespace CabinetSetup
{
  enum class Result { NotNeeded, AlreadySet, Changed, Seeded, BadFile };

  // A cabinet by itself, or one of two that are linked (GameShare.h)
  enum class Link { Alone, First, Second };

  // The first of these values that the game knows
  inline const char *Known(const Game &game, LibretroNvramSettings::Setting setting, std::initializer_list<const char *> values)
  {
    for (const char *value : values)
    {
      if (LibretroNvramSettings::IsValueSupported(&game, setting, value))
        return value;
    }
    return nullptr;
  }

  inline LibretroNvramSettings::Selection SettingsFor(const Game &game, Link link = Link::Alone)
  {
    using namespace LibretroNvramSettings;
    Selection selection;
    if (GetSettingInfo(&game, Setting::LinkMode))
    {
      // The first is the master, the second its slave, with a number of its own
      const char *&mode = selection.values[unsigned(Setting::LinkMode)], *&id = selection.values[unsigned(Setting::LinkId)];
      mode = GetDefaultValue(&game, Setting::LinkMode);
      id = nullptr;
      if (link == Link::First)
      {
        mode = Known(game, Setting::LinkMode, { "master", "master_car_1" });
        id = Known(game, Setting::LinkId, { "1", "seat_a" });
      }
      else if (link == Link::Second)
      {
        mode = Known(game, Setting::LinkMode, { "slave", "slave_car_2" });
        id = Known(game, Setting::LinkId, { "2", "seat_b" });
      }
    }
    switch (Detail::GetFamily(&game))
    {
    case Detail::Family::StarWars:
      // The deluxe cabinet has a force feedback stick and stops without it
      selection.values[unsigned(Setting::Cabinet)] = "upright";
      selection.normalizeAnalogInputs = true;
      break;
    case Detail::Family::Lamachin:
    case Detail::Family::LostWorld:
    case Detail::Family::OceanHunter:
      selection.normalizeAnalogInputs = true;
      break;
    default:
      break;
    }
    return selection;
  }

  inline bool Needed(const Game &game)
  {
    return LibretroNvramSettings::Detail::GetFamily(&game) != LibretroNvramSettings::Detail::Family::None &&
           SettingsFor(game).HasAny();
  }

  // The data of a block of a Supermodel block file: per block its length, name
  // length and comment length (32 bits, little endian), the name, the comment
  // and the data
  inline uint8_t *FindBlock(std::vector<uint8_t> &file, const char *name, size_t minSize)
  {
    size_t pos = 0;
    while (pos + 12 <= file.size())
    {
      uint32_t blockLen, nameLen, commentLen;
      memcpy(&blockLen, &file[pos], 4);
      memcpy(&nameLen, &file[pos + 4], 4);
      memcpy(&commentLen, &file[pos + 8], 4);
      if (blockLen < 12 || blockLen > file.size() - pos || 12 + uint64_t(nameLen) + commentLen > blockLen)
        return nullptr;
      std::string blockName((const char *)&file[pos + 12], nameLen);
      blockName = blockName.c_str();    // the stored name may end with a NUL
      const size_t data = pos + 12 + nameLen + commentLen;
      if (blockName == name)
        return data + minSize <= pos + blockLen ? &file[data] : nullptr;
      pos += blockLen;
    }
    return nullptr;
  }

  // Changes the contents of a .nv file. An EEPROM the game has not set up yet
  // first gets its starting contents.
  inline Result Apply(const Game &game, std::vector<uint8_t> &file, Link link = Link::Alone)
  {
    using LibretroNvramSettings::ApplyResult;
    if (!Needed(game))
      return Result::NotNeeded;
    uint8_t *eeprom = FindBlock(file, "93C46", 64 * sizeof(uint16_t));
    uint8_t *backup = FindBlock(file, "Backup RAM", 0x20000);
    if (!eeprom || !backup)
      return Result::BadFile;

    const auto selection = SettingsFor(game, link);
    uint16_t words[64];
    memcpy(words, eeprom, sizeof(words));
    bool seeded = false;
    ApplyResult result = LibretroNvramSettings::Apply(game, words, backup, 0x20000, selection);
    if (result == ApplyResult::InvalidLayout)
    {
      const auto *initial = LibretroInitialNvram::Find(game.name);
      if (!initial)
        return Result::BadFile;
      memcpy(words, initial->eeprom.data(), sizeof(words));
      seeded = true;
      result = LibretroNvramSettings::Apply(game, words, backup, 0x20000, selection);
    }
    if (result != ApplyResult::Changed && result != ApplyResult::Unchanged)
      return Result::BadFile;
    if (!seeded && result == ApplyResult::Unchanged)
      return Result::AlreadySet;
    memcpy(eeprom, words, sizeof(words));
    return seeded ? Result::Seeded : Result::Changed;
  }
}

#endif // INCLUDED_CABINETSETUP_H
