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
 * LogFiles.cpp
 *
 * Model3NX2 (December 2026). See LogFiles.h.
 */

#ifdef __SWITCH2__

#include "LogFiles.h"
#include "SwitchPlatform.h"
#include <cstring>
#include <cerrno>
#include <algorithm>
#include <cstdio>
#include <ctime>

namespace LogFiles
{
  const char *const kGames = "Log/Supermodel.log";
  const char *const kProblems = "Log/Problem.log";
  const char *const kSystem = "Log/System.log";

  namespace
  {
    // Over an hour of play is about 1.5 MB
    constexpr long kLargest = 4 * 1024 * 1024;
    constexpr long kShortened = 3 * 1024 * 1024;
    const char *const kMark = "======== ";

    long Size(const char *path)
    {
      FILE *f = fopen(path, "rb");
      if (!f)
        return -1;
      const long size = fseek(f, 0, SEEK_END) == 0 ? ftell(f) : -1;
      fclose(f);
      return size;
    }

    // The last `most` bytes
    std::string Tail(const char *path, long most)
    {
      std::string text;
      const long size = Size(path);
      FILE *f = size > 0 ? fopen(path, "rb") : nullptr;
      if (!f)
        return text;
      if (size > most)
        fseek(f, size - most, SEEK_SET);
      text.resize(size_t(size > most ? most : size));
      text.resize(fread(&text[0], 1, text.size(), f));
      fclose(f);
      return text;
    }

    // Writes a new file next to the old one first: a full card or the power
    // going off must not take the log along
    bool Replace(const char *path, const std::string &text)
    {
      const std::string fresh = std::string(path) + ".new";
      FILE *f = fopen(fresh.c_str(), "wb");
      if (!f)
        return false;
      const bool written = fwrite(text.data(), 1, text.size(), f) == text.size();
      if (fclose(f) != 0 || !written)
      {
        remove(fresh.c_str());
        return false;
      }
      remove(path);
      return rename(fresh.c_str(), path) == 0;
    }

    void Shorten(const char *path)
    {
      if (Size(path) <= kLargest)
        return;
      std::string text = Tail(path, kShortened);
      // Begin with a whole part, or at least a whole line
      size_t start = text.find(std::string("\n") + kMark);
      if (start == std::string::npos)
        start = text.find('\n');
      text.erase(0, start == std::string::npos ? 0 : start + 1);
      Replace(path, "(older parts were removed to keep this file small)\n\n" + text);
    }

    // Up to 0.4.5 there was a file for each run. Puts them into one, the
    // oldest first.
    void TakeOver(const char *path, const char *const *old, int count, bool older)
    {
      std::string text;
      bool any = false;
      for (int i = 0; i < count; i++)
      {
        const std::string part = Tail(old[i], 1024 * 1024);
        if (part.empty())
          continue;
        any = true;
        text += std::string(kMark) + "taken over from " + (old[i] + 4) + "\n" + part + "\n";
      }
      if (any)
      {
        const std::string now = Tail(path, kLargest);
        if (!Replace(path, older ? text + now : now + text))
          return;                     // try again next time, nothing is lost
      }
      for (int i = 0; i < count; i++)
        remove(old[i]);               // also the empty ones
    }
  }

  void Prepare()
  {
    static const char *const games[] = { "Log/Supermodel.3.log", "Log/Supermodel.2.log", "Log/Supermodel.1.log" };
    static const char *const problems[] = { "Log/Problem_5.log", "Log/Problem_4.log", "Log/Problem_3.log", "Log/Problem_2.log", "Log/Problem_1.log" };
    static const char *const system[] = { "Log/stdout.log", "Log/stderr.log" };
    TakeOver(kGames, games, 3, true);
    TakeOver(kProblems, problems, 5, true);
    TakeOver(kSystem, system, 2, true);
    for (const char *file : { kGames, kProblems, kSystem })
      Shorten(file);
  }

  std::string Heading(const std::string &what)
  {
    char date[32] = "";
    const time_t now = time(nullptr);
    if (const struct tm *local = localtime(&now))
      strftime(date, sizeof(date), "%Y-%m-%d %H:%M:%S", local);
    return std::string("\n") + kMark + date + "  " SWITCH_APP_NAME " " SWITCH_APP_VERSION "  " + what + "\n";
  }

  std::string Newest(const char *file, int most)
  {
    std::string text = Tail(file, 512 * 1024);
    const size_t start = text.rfind(std::string("\n") + kMark);
    if (start != std::string::npos)
      text.erase(0, start + 1);
    size_t at = text.size();
    for (int lines = 0; at > 0; at--)
    {
      if (text[at - 1] == '\n' && ++lines > most)
        break;
    }
    if (at > 0)
    {
      const size_t end = text.find('\n');
      const std::string heading = text.compare(0, 8, "========") == 0 && end != std::string::npos && end < at ? text.substr(0, end + 1) + "...\n" : "";
      text = heading + text.substr(at);
    }
    return text;
  }

  bool Append(const char *file, const std::string &text)
  {
    FILE *f = fopen(file, "ab");
    if (!f)
      return false;
    const bool written = fwrite(text.data(), 1, text.size(), f) == text.size();
    return fclose(f) == 0 && written;
  }

  void Begin(const char *file, const std::string &text)
  {
    const long before = std::max(Size(file), 0L);
    if (Append(file, text) && Size(file) > before)
    {
      fprintf(stderr, "Log: %s goes on, %ld KB so far\n", file, before / 1024);
      return;
    }
    const int problem = errno;
    const std::string aside = std::string(file) + ".old";
    remove(aside.c_str());
    const bool moved = rename(file, aside.c_str()) == 0, written = Append(file, text);
    fprintf(stderr, "Log: %s could not be written (%s). %s\n", file, strerror(problem),
            written ? moved ? "It is now called .old, and a new one begins." : "A new one begins." : "Neither can a new one.");
  }
}

#endif // __SWITCH2__
