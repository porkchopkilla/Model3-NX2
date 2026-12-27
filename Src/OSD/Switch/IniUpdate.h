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
 * IniUpdate.h
 *
 * Model3NX2 (December 2026): changes a few settings in the text of
 * Supermodel.ini, for options changed during a game. Everything else in the
 * file, comments and per-game sections included, stays as it is.
 */

#ifndef INCLUDED_INIUPDATE_H
#define INCLUDED_INIUPDATE_H

#include <cctype>
#include <string>
#include <utility>
#include <vector>

namespace IniUpdate
{
  inline std::string Trim(const std::string &s)
  {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace((unsigned char)s[a])) a++;
    while (b > a && std::isspace((unsigned char)s[b - 1])) b--;
    return s.substr(a, b - a);
  }

  // Sets each key in the [ Global ] section, adding it there if it is missing.
  inline std::string Apply(const std::string &text, const std::vector<std::pair<std::string, std::string>> &values)
  {
    std::string out;
    std::vector<bool> done(values.size(), false);
    bool sawGlobal = false, inGlobal = false;
    const std::string eol = text.find("\r\n") != std::string::npos ? "\r\n" : "\n";

    auto addMissing = [&]() {
      for (size_t i = 0; i < values.size(); i++)
      {
        if (!done[i])
          out += values[i].first + " = " + values[i].second + eol;
        done[i] = true;
      }
    };

    size_t pos = 0;
    while (pos < text.size())
    {
      size_t end = text.find('\n', pos);
      const std::string line = text.substr(pos, end == std::string::npos ? std::string::npos : end - pos + 1);
      pos = end == std::string::npos ? text.size() : end + 1;

      const std::string t = Trim(line);
      if (!t.empty() && t[0] == '[')
      {
        if (inGlobal)
          addMissing();
        const size_t close = t.find(']');
        inGlobal = close != std::string::npos && Trim(t.substr(1, close - 1)) == "Global";
        sawGlobal |= inGlobal;
      }
      else if (inGlobal && !t.empty() && t[0] != ';')
      {
        const size_t eq = t.find('=');
        const std::string key = eq == std::string::npos ? std::string() : Trim(t.substr(0, eq));
        bool replaced = false;
        for (size_t i = 0; i < values.size(); i++)
        {
          if (key == values[i].first)
          {
            out += key + " = " + values[i].second + eol;
            done[i] = replaced = true;
          }
        }
        if (replaced)
          continue;
      }
      out += line;
    }

    if (!out.empty() && out.back() != '\n')
      out += eol;
    if (!sawGlobal)
      out += "[ Global ]" + eol;
    if (inGlobal || !sawGlobal)
      addMissing();
    return out;
  }
}

#endif // INCLUDED_INIUPDATE_H
