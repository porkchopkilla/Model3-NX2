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
 * Model2Settings.h
 *
 * Model3NX2 (December 2026): where the Model 2 games keep what an operator
 * sets for linked cabinets in the test menu (master or slave, the cabinet's
 * number), and the checksums over it. Only the bytes themselves; who reads and
 * writes them is Model2Cabinet.cpp.
 *
 * Where a setting lies was found by comparing the memories of cabinets that
 * were set differently in their test menus (Virtual-On's and Daytona's are
 * also described by the m2-hle2 project). Nothing is written that does not
 * look the way it should: the signature, the checksum or the second copy, and
 * the settings have to be right first.
 *
 * The checksum of INDY 500, Motor Raid and Over Rev looks like a CRC, but adds
 * where a CRC has an exclusive or. That and its two starting values are known
 * from Keisho (sm2-emu); the code is not from there. It gives the right sum for
 * all 17 blocks of settings at hand that these games have written themselves.
 */

#ifndef INCLUDED_MODEL2SETTINGS_H
#define INCLUDED_MODEL2SETTINGS_H

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace Model2Settings
{
  enum class Sum
  {
    CRC,            // CCITT, begins with 0; the result is combined with "extra"
    CRCOnes,        // the same, begins with FFFF
    Bytes,          // all bytes, added
    VirtualOn,      // a CRC over 32 bits that begins with a pattern
    Added           // nearly the same, see Checksum(). "extra": the lower half of the pattern
  };

  struct Change { uint8_t at, mask, cabinet[2]; };

  struct Layout
  {
    const char *game;               // or its parent
    enum Place { EEPROM, Backup, BackupAndIOBoard } place;
    const char *signature;          // at 0 of the memory, or null
    Sum sum;
    uint16_t extra;
    uint16_t sumAt, from, to;       // the checksum (16 bits) is over from <= x < to
    uint16_t lengthAt;              // where the size of the block has to be (= to), or 0
    uint16_t copyAfter;             // the second copy, from the checksum on, comes so many bytes later. 0: none
    Change changes[4];              // offsets in the first copy
  };

  constexpr int kLayouts = 9;
  inline const Layout *Layouts()
  {
    static const Layout layouts[kLayouts] = {
      // LINK ID and CAR NUMBER
      { "daytona",  Layout::BackupAndIOBoard, "SEGA", Sum::CRC, 0, 0x08, 0x0a, 0x80, 0, 0x80, { { 0x0b, 0xff, { 1, 2 } }, { 0x0c, 0xff, { 0, 1 } } } },
      // LINK TYPE (CAR 1 is the master)
      { "srallyc",  Layout::EEPROM, nullptr, Sum::CRCOnes, 0xffff, 0x00, 0x02, 0x24, 2, 0, { { 0x0b, 0xff, { 1, 2 } } } },
      // CABINET TYPE, which has to be TWIN, LINK TYPE and the number
      { "manxtt",   Layout::EEPROM, nullptr, Sum::CRCOnes, 0xffff, 0x00, 0x02, 0x38, 2, 0, { { 0x0a, 0xff, { 1, 1 } }, { 0x0b, 0xff, { 1, 2 } }, { 0x0c, 0xff, { 0, 1 } } } },
      // LINK TYPE: CAR 1, CAR 2
      { "stcc",     Layout::EEPROM, "SEGASTC", Sum::CRC, 0x8781, 0x08, 0x10, 0x80, 0, 0, { { 0x10, 0xe0, { 0x20, 0x40 } } } },
      // How many are linked, alone, master, number
      { "sgt24h",   Layout::EEPROM, "S32A", Sum::Bytes, 0, 0x08, 0x0a, 0x28, 0, 0x20, { { 0x19, 0xff, { 2, 2 } }, { 0x1a, 0xff, { 0, 0 } }, { 0x1b, 0xff, { 1, 0 } }, { 0x1c, 0xff, { 0, 1 } } } },
      // NETWORK TYPE and CABINET ID
      { "indy500",  Layout::EEPROM, "S32A", Sum::Added, 0xec00, 0x08, 0x0a, 0x2c, 0, 0x24, { { 0x1e, 0xff, { 1, 2 } }, { 0x1f, 0xff, { 0, 1 } } } },
      { "motoraid", Layout::EEPROM, "S32A", Sum::Added, 0xec00, 0x08, 0x0a, 0x2c, 0, 0x24, { { 0x1e, 0xff, { 1, 2 } }, { 0x1f, 0xff, { 0, 1 } } } },
      // Number, and how many others there are
      { "overrev",  Layout::EEPROM, "S32A", Sum::Added, 0xeb00, 0x08, 0x0a, 0x3c, 0, 0x34, { { 0x35, 0xff, { 0, 1 } }, { 0x36, 0xff, { 1, 1 } } } },
      // Its role on the link
      { "von",      Layout::Backup, nullptr, Sum::VirtualOn, 0, 0x14, 0x16, 0x38, 0, 0x20c, { { 0x28, 0xff, { 1, 0 } } } },
    };
    return layouts;
  }

  inline uint16_t TableCRC(unsigned index)
  {
    uint16_t crc = uint16_t(index << 8);
    for (int bit = 0; bit < 8; bit++)
      crc = uint16_t((crc << 1) ^ ((crc & 0x8000) ? 0x1021 : 0));
    return crc;
  }

  // copy: how far the copy that is meant lies behind the first one
  inline uint16_t Checksum(const Layout &layout, const uint8_t *memory, size_t copy)
  {
    const uint8_t *p = memory + copy + layout.from, *const end = memory + copy + layout.to;
    if (layout.sum == Sum::Bytes)
    {
      uint16_t sum = 0;
      while (p < end)
        sum = uint16_t(sum + *p++);
      return sum;
    }
    if (layout.sum == Sum::VirtualOn)
    {
      uint32_t c = 0xdebdeb00;
      while (p < end)
        c = ((c + *p++) << 8) ^ (uint32_t(TableCRC(c >> 24)) << 16);
      return uint16_t(TableCRC(c >> 24) ^ (c >> 8));
    }
    if (layout.sum == Sum::Added)
    {
      uint32_t c = 0xdebd0000 | layout.extra;
      while (p < end)
      {
        c += *p++;
        for (int bit = 0; bit < 8; bit++)
          c = (c << 1) + ((c & 0x80000000) ? 0x10210000 : 0);
      }
      return uint16_t(c >> 16);
    }
    uint16_t c = layout.sum == Sum::CRCOnes ? 0xffff : 0;
    while (p < end)
      c = uint16_t((c << 8) ^ TableCRC((c >> 8) ^ *p++));
    return uint16_t(c ^ layout.extra);
  }

  inline uint16_t StoredSum(const Layout &layout, const uint8_t *memory, size_t copy)
  {
    return uint16_t(memory[copy + layout.sumAt] | memory[copy + layout.sumAt + 1] << 8);
  }

  inline void StoreSum(const Layout &layout, uint8_t *memory, size_t copy, uint16_t sum)
  {
    memory[copy + layout.sumAt] = uint8_t(sum);
    memory[copy + layout.sumAt + 1] = uint8_t(sum >> 8);
  }

  inline int Copies(const Layout &layout) { return layout.copyAfter ? 2 : 1; }

  // So much of a memory is looked at
  inline size_t Size(const Layout &layout) { return size_t(layout.copyAfter) + layout.to; }

  // Has the game written this copy? Checks what can be checked.
  inline bool Valid(const Layout &layout, const uint8_t *memory, int which)
  {
    const size_t copy = size_t(which) * layout.copyAfter;
    // (Daytona's copies have the signature each, the others' share the first one)
    const size_t signature = layout.place == Layout::BackupAndIOBoard ? copy : 0;
    if (layout.signature && memcmp(memory + signature, layout.signature, strlen(layout.signature)) != 0)
      return false;
    if (layout.lengthAt && memory[layout.lengthAt] != layout.to)
      return false;
    if (layout.sum == Sum::VirtualOn && (memory[copy + 0x10] != uint8_t(layout.copyAfter) || memory[copy + 0x11] != layout.copyAfter >> 8))
      return false;
    return StoredSum(layout, memory, copy) == Checksum(layout, memory, copy);
  }

  inline bool IsSet(const Layout &layout, const uint8_t *memory, int which, int cabinet)
  {
    for (const Change &change : layout.changes)
    {
      if ((memory[size_t(which) * layout.copyAfter + change.at] & change.mask) != change.cabinet[cabinet])
        return false;
    }
    return true;
  }

  inline void Set(const Layout &layout, uint8_t *memory, int which, int cabinet)
  {
    const size_t copy = size_t(which) * layout.copyAfter;
    for (const Change &change : layout.changes)
    {
      uint8_t &byte = memory[copy + change.at];
      byte = uint8_t((byte & ~change.mask) | change.cabinet[cabinet]);
    }
    StoreSum(layout, memory, copy, Checksum(layout, memory, copy));
  }
}

#endif // INCLUDED_MODEL2SETTINGS_H
