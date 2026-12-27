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
 * RomCheck.cpp
 *
 * Model3NX2 (December 2026). See RomCheck.h.
 */

#ifdef __SWITCH2__

#include "RomCheck.h"
#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>
#include <sys/stat.h>
#include <zlib.h>

namespace RomCheck
{
  namespace
  {
    constexpr size_t kPart = 1024 * 1024;
    constexpr size_t kBlock = 4096;
    constexpr uint64_t kBlankRun = 64 * 1024;     // compressed data never has that many equal bytes in a row
    constexpr size_t kTail = 66 * 1024;           // where a zip's closing record can be

    std::string Megabytes(uint64_t bytes)
    {
      char text[32];
      if (bytes < 1000000)
        snprintf(text, sizeof(text), "%llu bytes", (unsigned long long)bytes);
      else
        snprintf(text, sizeof(text), "%.1f MB", double(bytes) / 1e6);
      return text;
    }

    uint32_t Read32(const uint8_t *p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }

    bool Equal(const uint8_t *p, size_t size)
    {
      return size && memcmp(p, p + 1, size - 1) == 0;
    }

    // What the first bytes say it is, if that is not a zip
    std::string Kind(const uint8_t *p, size_t size)
    {
      if (size >= 6 && memcmp(p, "7z\xBC\xAF\x27\x1C", 6) == 0)
        return "a 7z archive with the name of a zip. Unpack it on the computer and pack the files as a zip";
      if (size >= 4 && memcmp(p, "Rar!", 4) == 0)
        return "a RAR archive with the name of a zip. Unpack it on the computer and pack the files as a zip";
      size_t at = 0;
      while (at < size && (p[at] == ' ' || p[at] == '\r' || p[at] == '\n' || p[at] == '\t' || p[at] >= 0xEF))
        at++;
      if (at < size && (p[at] == '<' || p[at] == '{'))
        return "a web page, not the game: the download site sent a page instead of the file";
      return "";
    }
  }

  Finding Look(const std::string &path)
  {
    Finding found;
    struct stat st;
    if (stat(path.c_str(), &st) != 0)
    {
      found.text = "The file is not there (error " + std::to_string(errno) + ").";
      return found;
    }
    if (S_ISDIR(st.st_mode))
    {
      found.text = "It is a folder, not a file. The console also shows a file as a folder if its archive attribute is set.";
      return found;
    }
    const uint64_t size = uint64_t(st.st_size);
    if (size == 0)
    {
      found.text = "The file is empty (0 bytes): it was never copied, only its name.";
      return found;
    }
    std::unique_ptr<FILE, int (*)(FILE *)> file(fopen(path.c_str(), "rb"), fclose);
    if (!file)
    {
      found.text = "The console cannot open the file (error " + std::to_string(errno) + ").";
      return found;
    }

    std::vector<uint8_t> part(kPart), tail;
    uint8_t first[16] = {};
    uint64_t at = 0, blank = 0, blankFrom = 0, blankTo = 0, run = 0;
    unsigned blankPlaces = 0;
    uint8_t runByte = 0;
    bool readFailed = false;
    uLong crc = crc32(0, nullptr, 0);
    auto endRun = [&](uint64_t end) {
      if (run >= kBlankRun)
      {
        blank += run;
        if (!blankPlaces++)
          blankFrom = end - run;
        blankTo = end;
      }
      run = 0;
    };
    while (at < size)
    {
      const size_t want = size_t(std::min<uint64_t>(kPart, size - at));
      const size_t got = fread(part.data(), 1, want, file.get());
      if (at == 0)
        memcpy(first, part.data(), std::min(got, sizeof(first)));
      crc = crc32(crc, part.data(), uInt(got));
      for (size_t i = 0; i < got; i += kBlock)
      {
        const size_t n = std::min(kBlock, got - i);
        const bool equal = Equal(&part[i], n);
        if (run && (!equal || part[i] != runByte))
          endRun(at + i);
        if (equal)
        {
          runByte = part[i];
          run += n;
        }
      }
      tail.insert(tail.end(), part.begin(), part.begin() + std::ptrdiff_t(got));
      if (tail.size() > kTail)
        tail.erase(tail.begin(), tail.end() - std::ptrdiff_t(kTail));
      at += got;
      if (got != want)
      {
        readFailed = true;
        break;
      }
    }
    endRun(at);

    char text[200];
    snprintf(text, sizeof(text), "%llu bytes, CRC32 %08lX, starts with %02X %02X %02X %02X %02X %02X %02X %02X", (unsigned long long)size,
             (unsigned long)crc, first[0], first[1], first[2], first[3], first[4], first[5], first[6], first[7]);
    found.details = path + ": " + text;

    if (readFailed)
    {
      found.text = "The SD card cannot read this file at " + Megabytes(at) + " of " + Megabytes(size) + " (error " + std::to_string(errno) +
        "). The card or its file system is damaged: check it on the computer.";
      return found;
    }

    // The closing record: the last one that fits
    int64_t missing = 0;
    bool hasEnd = false;
    for (size_t i = tail.size() >= 22 ? tail.size() - 22 + 1 : 0; i-- > 0 && !hasEnd;)
    {
      if (memcmp(&tail[i], "PK\5\6", 4) != 0)
        continue;
      hasEnd = true;
      const uint32_t length = Read32(&tail[i + 12]), offset = Read32(&tail[i + 16]);
      if (offset != 0xFFFFFFFFu)                    // else a zip64 record says it
        missing = int64_t(offset) + length - int64_t(size - tail.size() + i);
    }
    const bool zip = memcmp(first, "PK", 2) == 0;
    if (blank)
      found.details += ", blank: " + std::to_string(blank) + " bytes in " + std::to_string(blankPlaces) + " places from " +
        std::to_string(blankFrom) + " to " + std::to_string(blankTo);
    found.details += hasEnd ? missing ? ", " + std::to_string(missing) + " bytes missing" : ", closing record fine" : ", no closing record";

    const std::string kind = Kind(first, sizeof(first));
    if (!zip && !kind.empty())
      found.text = "It is " + kind + ".";
    else if (blank >= size - size / 50)
      found.text = "All " + Megabytes(size) + " of it are blank: the copy only reserved the room.";
    else if (blank && !hasEnd)
      found.text = Megabytes(blank) + " of its " + Megabytes(size) + " are blank, also at the end: the copy to the SD card did not finish.";
    else if (missing > 0)
      found.text = Megabytes(uint64_t(missing)) + " are missing from the middle of it (it has " + Megabytes(size) + ").";
    else if (zip && !hasEnd)
      found.text = "The end of it is missing (it has " + Megabytes(size) + "): the download or the copy stopped early.";
    else if (!zip && !hasEnd)
      found.text = "It is not a zip file (" + Megabytes(size) + ").";
    else if (blank)
      found.text = Megabytes(blank) + " of its " + Megabytes(size) + " are blank, from " + Megabytes(blankFrom) + " on: the copy left holes, or the SD card lost them.";
    return found;
  }
}

#endif // __SWITCH2__
