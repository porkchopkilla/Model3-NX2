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
 * ReleaseInfo.h
 *
 * Model3NX2 (December 2026): reads GitHub's answer about the latest release,
 * and compares version numbers. No console or network code, so it can be
 * tested on a PC.
 */

#ifndef INCLUDED_RELEASEINFO_H
#define INCLUDED_RELEASEINFO_H

#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace ReleaseInfo
{
  // ---- JSON, just what is needed to read an answer

  struct Json
  {
    enum Type { Null, Bool, Number, String, Array, Object } type = Null;
    bool boolean = false;
    double number = 0;
    std::string text;
    std::vector<Json> items;
    std::map<std::string, Json> members;

    // A member that is not there is Null
    const Json &operator[](const char *name) const
    {
      static const Json none;
      const auto it = members.find(name);
      return it == members.end() ? none : it->second;
    }
  };

  class JsonReader
  {
  public:
    explicit JsonReader(const std::string &text) : p(text.data()), end(text.data() + text.size()) {}

    bool Read(Json &out)
    {
      return Value(out, 0) && (Space(), p == end);
    }

  private:
    const char *p, *end;

    void Space()
    {
      while (p < end && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r'))
        p++;
    }

    bool Word(const char *word)
    {
      const size_t n = std::strlen(word);
      if (size_t(end - p) < n || std::strncmp(p, word, n) != 0)
        return false;
      p += n;
      return true;
    }

    static void Utf8(std::string &s, uint32_t c)
    {
      if (c < 0x80)
        s += char(c);
      else if (c < 0x800)
      {
        s += char(0xC0 | c >> 6);
        s += char(0x80 | (c & 0x3F));
      }
      else if (c < 0x10000)
      {
        s += char(0xE0 | c >> 12);
        s += char(0x80 | (c >> 6 & 0x3F));
        s += char(0x80 | (c & 0x3F));
      }
      else
      {
        s += char(0xF0 | c >> 18);
        s += char(0x80 | (c >> 12 & 0x3F));
        s += char(0x80 | (c >> 6 & 0x3F));
        s += char(0x80 | (c & 0x3F));
      }
    }

    bool Hex4(uint32_t &c)
    {
      if (end - p < 4)
        return false;
      c = 0;
      for (int i = 0; i < 4; i++, p++)
      {
        if (!std::isxdigit((unsigned char)*p))
          return false;
        c = c * 16 + uint32_t(*p <= '9' ? *p - '0' : (*p | 32) - 'a' + 10);
      }
      return true;
    }

    bool Text(std::string &out)
    {
      if (p >= end || *p != '"')
        return false;
      for (p++; p < end && *p != '"';)
      {
        if (*p != '\\')
        {
          out += *p++;
          continue;
        }
        if (++p >= end)
          return false;
        const char c = *p++;
        switch (c)
        {
        case 'n': out += '\n'; break;
        case 't': out += '\t'; break;
        case 'r': out += '\r'; break;
        case 'b': case 'f': out += ' '; break;
        case '"': case '\\': case '/': out += c; break;
        case 'u':
        {
          uint32_t u, low;
          if (!Hex4(u))
            return false;
          if (u >= 0xD800 && u < 0xDC00)            // half of a pair
          {
            if (!Word("\\u") || !Hex4(low) || low < 0xDC00 || low > 0xDFFF)
              return false;
            u = 0x10000 + ((u - 0xD800) << 10) + (low - 0xDC00);
          }
          Utf8(out, u);
          break;
        }
        default: return false;
        }
      }
      return p < end && *p++ == '"';
    }

    bool Value(Json &out, int depth)
    {
      if (depth > 32)
        return false;
      Space();
      if (p >= end)
        return false;
      switch (*p)
      {
      case '{':
        out.type = Json::Object;
        p++;
        Space();
        if (p < end && *p == '}')
          return p++, true;
        for (;;)
        {
          std::string name;
          Space();
          if (!Text(name))
            return false;
          Space();
          if (p >= end || *p++ != ':' || !Value(out.members[name], depth + 1))
            return false;
          Space();
          if (p < end && *p == ',')
          {
            p++;
            continue;
          }
          return p < end && *p++ == '}';
        }
      case '[':
        out.type = Json::Array;
        p++;
        Space();
        if (p < end && *p == ']')
          return p++, true;
        for (;;)
        {
          out.items.emplace_back();
          if (!Value(out.items.back(), depth + 1))
            return false;
          Space();
          if (p < end && *p == ',')
          {
            p++;
            continue;
          }
          return p < end && *p++ == ']';
        }
      case '"':
        out.type = Json::String;
        return Text(out.text);
      case 't': out.type = Json::Bool; out.boolean = true; return Word("true");
      case 'f': out.type = Json::Bool; return Word("false");
      case 'n': return Word("null");
      default:
      {
        const std::string number(p, std::min<size_t>(size_t(end - p), 32));    // strtod needs a terminator
        char *stop;
        out.type = Json::Number;
        out.number = std::strtod(number.c_str(), &stop);
        p += stop - number.c_str();
        return stop != number.c_str();
      }
      }
    }
  };

  // ---- Versions

  // Below, equal or above 0, as strcmp. "v" in front does not matter, missing
  // numbers are 0, and 1.2.0-beta.1 comes before 1.2.0.
  inline int CompareVersions(const char *a, const char *b)
  {
    a += *a == 'v' || *a == 'V';
    b += *b == 'v' || *b == 'V';
    auto number = [](const char *&s) {
      long n = 0;
      while (std::isdigit((unsigned char)*s))
        n = n < 100000000 ? n * 10 + (*s++ - '0') : (s++, n);
      return n;
    };
    for (int i = 0; i < 4; i++)
    {
      const long x = number(a), y = number(b);
      if (x != y)
        return x < y ? -1 : 1;
      a += *a == '.';
      b += *b == '.';
    }
    if (!*a || !*b)
      return *a ? -1 : *b ? 1 : 0;
    while (*a && *b)
    {
      if (std::isdigit((unsigned char)*a) && std::isdigit((unsigned char)*b))
      {
        const long x = number(a), y = number(b);
        if (x != y)
          return x < y ? -1 : 1;
      }
      else if (*a != *b)
        return *a < *b ? -1 : 1;
      else
      {
        a++;
        b++;
      }
    }
    return *a ? 1 : *b ? -1 : 0;
  }

  // ---- The release

  struct Release
  {
    std::string version;      // the tag without "v"
    std::string notes;
    std::string url;          // of the .nro
    uint64_t size = 0;
    std::string sha256;       // lower case hex, empty if GitHub gave none
  };

  // False with `error` if there is nothing to download. `urlStart`: where the
  // file must come from. `nroName` is preferred over another .nro.
  inline bool Parse(const std::string &answer, const std::string &urlStart, const std::string &nroName, Release &out, std::string &error)
  {
    Json json;
    if (!JsonReader(answer).Read(json) || json.type != Json::Object || json["tag_name"].type != Json::String)
    {
      error = "GitHub's answer could not be read";
      return false;
    }
    out = Release();
    out.version = json["tag_name"].text;
    if (!out.version.empty() && (out.version[0] == 'v' || out.version[0] == 'V'))
      out.version.erase(0, 1);
    if (out.version.empty() || !std::isdigit((unsigned char)out.version[0]))
    {
      error = "the latest release has no version number";
      return false;
    }
    for (char c : json["body"].text)
    {
      if (c != '\r')
        out.notes += c;
    }

    const Json *best = nullptr;
    for (const Json &asset : json["assets"].items)
    {
      const std::string &name = asset["name"].text;
      if (name.size() < 5 || name.compare(name.size() - 4, 4, ".nro") != 0)
        continue;
      if (!best || name == nroName)
        best = &asset;
    }
    if (!best)
    {
      error = "version " + out.version + " has no .nro file yet";
      return false;
    }
    out.url = (*best)["browser_download_url"].text;
    out.size = uint64_t((*best)["size"].number > 0 ? (*best)["size"].number : 0);
    if (out.url.compare(0, urlStart.size(), urlStart) != 0)
    {
      error = "the file is not in the Model3NX2 repository";
      return false;
    }
    const std::string &digest = (*best)["digest"].text;
    if (digest.compare(0, 7, "sha256:") == 0 && digest.size() == 7 + 64)
    {
      for (size_t i = 7; i < digest.size(); i++)
        out.sha256 += char(std::tolower((unsigned char)digest[i]));
    }
    return true;
  }

  // The first 32 bytes of a downloaded file belong to a program for the
  // console, and the file holds all of it
  inline bool IsNro(const unsigned char (&start)[32], uint64_t fileSize)
  {
    const uint32_t size = uint32_t(start[0x18]) | uint32_t(start[0x19]) << 8 | uint32_t(start[0x1A]) << 16 | uint32_t(start[0x1B]) << 24;
    return std::memcmp(start + 0x10, "NRO0", 4) == 0 && size >= 0x1000 && size <= fileSize;
  }
}

#endif // INCLUDED_RELEASEINFO_H
