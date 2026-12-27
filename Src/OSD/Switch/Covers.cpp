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
 * Covers.cpp
 *
 * Model3NX2 (December 2026). See Covers.h.
 */

#ifdef __SWITCH2__

#include "Covers.h"
#include "SwitchPlatform.h"
#include <algorithm>
#include <cctype>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <dirent.h>
#include <map>
#include <mutex>
#include <set>
#include <thread>
#include <vector>

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO_WARNINGS
#include "Pkgs/stb_image.h"

namespace Covers
{
  namespace
  {
    constexpr int kSmallHeight = 96, kSmallWidth = int(kSmallHeight * kSmallShape);
    constexpr size_t kLargeKept = 12;

    struct Pixels
    {
      int width = 0, height = 0;          // 0: no cover
      std::vector<uint8_t> rgba;
    };
    struct Result
    {
      std::string set;
      Pixels small_, large;
      bool withLarge = false;
      float tint[3] = {};
    };

    // Between the threads
    std::mutex s_mutex;
    std::condition_variable s_wake;
    std::deque<std::string> s_smallWanted;
    std::string s_largeWanted;            // only the last one asked for counts
    std::string s_largeRead;              // the thread is at it
    std::deque<Result> s_results;
    bool s_quit = false;
    std::thread s_thread;

    // Of the thread that draws
    std::map<std::string, Picture> s_small, s_large;
    std::deque<std::string> s_largeOrder; // the oldest first
    std::set<std::string> s_asked;        // small ones on their way

    std::string Lower(std::string text)
    {
      for (char &c : text)
        c = char(std::tolower(uint8_t(c)));
      return text;
    }

    // Games to the files of their covers. Looked up here, a game without a cover
    // costs no time on the SD card.
    std::map<std::string, std::string> FindFiles()
    {
      static const char *const endings[] = { ".png", ".jpg", ".jpeg" };       // the first one counts
      const std::string folder = SWITCH_SUPERMODEL_ROOT "/Covers";
      std::map<std::string, std::string> files;
      std::map<std::string, int> rank;
      if (DIR *dir = opendir(folder.c_str()))
      {
        while (const dirent *entry = readdir(dir))
        {
          const std::string name = entry->d_name, lower = Lower(name);
          for (int e = 0; e < 3; e++)
          {
            const size_t length = std::string(endings[e]).size();
            if (lower.size() <= length || lower.compare(lower.size() - length, length, endings[e]))
              continue;
            const std::string set = lower.substr(0, lower.size() - length);
            if (!files.count(set) || e < rank[set])
            {
              files[set] = folder + "/" + name;
              rank[set] = e;
            }
          }
        }
        closedir(dir);
      }
      return files;
    }

    // The colour that stands out: the average, where strong colours count for more
    void FindTint(const uint8_t *pixels, int width, int height, float (&tint)[3])
    {
      double sum[3] = {}, weights = 0.0;
      const int step = std::max(1, std::min(width, height) / 64);
      for (int y = 0; y < height; y += step)
      {
        for (int x = 0; x < width; x += step)
        {
          const uint8_t *p = pixels + (size_t(y) * width + x) * 4;
          const int most = std::max({ p[0], p[1], p[2] }), least = std::min({ p[0], p[1], p[2] });
          const double strong = double(most - least) / 255.0;
          const double weight = (0.02 + strong * strong) * p[3];
          for (int c = 0; c < 3; c++)
            sum[c] += p[c] * weight;
          weights += weight;
        }
      }
      for (int c = 0; c < 3; c++)
        tint[c] = weights > 0.0 ? float(sum[c] / weights / 255.0) : 0.0f;
    }

    // The middle of a picture in the shape of the small ones, each pixel the
    // average of those it stands for
    Pixels MakeSmall(const uint8_t *from, int width, int height)
    {
      Pixels to;
      to.width = kSmallWidth;
      to.height = kSmallHeight;
      to.rgba.resize(size_t(to.width) * to.height * 4);
      const double unit = std::min(double(width) / to.width, double(height) / to.height);
      const double left = (width - unit * to.width) * 0.5, top = (height - unit * to.height) * 0.5;
      for (int y = 0; y < to.height; y++)
      {
        const int y0 = std::clamp(int(top + y * unit), 0, height - 1), y1 = std::clamp(int(top + (y + 1) * unit), y0 + 1, height);
        for (int x = 0; x < to.width; x++)
        {
          const int x0 = std::clamp(int(left + x * unit), 0, width - 1), x1 = std::clamp(int(left + (x + 1) * unit), x0 + 1, width);
          uint32_t sum[4] = {};
          for (int v = y0; v < y1; v++)
          {
            const uint8_t *p = from + (size_t(v) * width + x0) * 4;
            for (int u = x0; u < x1; u++, p += 4)
              for (int c = 0; c < 4; c++)
                sum[c] += p[c];
          }
          const uint32_t count = uint32_t(y1 - y0) * uint32_t(x1 - x0);
          uint8_t *d = &to.rgba[(size_t(y) * to.width + x) * 4];
          for (int c = 0; c < 4; c++)
            d[c] = uint8_t((sum[c] + count / 2) / count);
        }
      }
      return to;
    }

    void Read(const std::string &file, Result &result)
    {
      int w = 0, h = 0, n = 0;
      uint8_t *pixels = stbi_load(file.c_str(), &w, &h, &n, 4);
      if (!pixels)
        return;
      // Half of a big one, and again, so that a cover stays a few MB at most
      while (w > 1024 || h > 1024)
      {
        const int nw = std::max(w / 2, 1), nh = std::max(h / 2, 1), right = w > 1 ? 4 : 0, below = h > 1 ? w * 4 : 0;
        for (int y = 0; y < nh; y++)
        {
          for (int x = 0; x < nw; x++)
          {
            const uint8_t *a = pixels + ((size_t(y) * 2) * w + x * 2) * 4, *b = a + below;
            uint8_t *d = pixels + (size_t(y) * nw + x) * 4;
            for (int c = 0; c < 4; c++)
              d[c] = uint8_t((a[c] + a[c + right] + b[c] + b[c + right] + 2) / 4);
          }
        }
        w = nw;
        h = nh;
      }
      FindTint(pixels, w, h, result.tint);
      result.small_ = MakeSmall(pixels, w, h);
      if (result.withLarge)
      {
        result.large.width = w;
        result.large.height = h;
        result.large.rgba.assign(pixels, pixels + size_t(w) * h * 4);
      }
      stbi_image_free(pixels);
    }

    void Work()
    {
      const std::map<std::string, std::string> files = FindFiles();
      std::set<std::string> done;         // their small ones have been made
      std::unique_lock<std::mutex> lock(s_mutex);
      for (;;)
      {
        // What has been read waits here for the drawing: not too many at once
        s_wake.wait(lock, [] { return s_quit || ((!s_largeWanted.empty() || !s_smallWanted.empty()) && s_results.size() < 8); });
        if (s_quit)
          return;
        Result result;
        if (!s_largeWanted.empty())
        {
          result.set.swap(s_largeWanted);
          result.withLarge = true;
          s_largeRead = result.set;
        }
        else
        {
          result.set = s_smallWanted.front();
          s_smallWanted.pop_front();
          if (done.count(result.set))
            continue;
        }
        done.insert(result.set);
        lock.unlock();
        const auto file = files.find(Lower(result.set));
        if (file != files.end())
          Read(file->second, result);
        lock.lock();
        s_largeRead.clear();
        s_results.push_back(std::move(result));
      }
    }

    void Start()
    {
      if (s_thread.joinable())
        return;
      s_quit = false;
      s_thread = std::thread(Work);
    }

    Picture Upload(const Pixels &pixels, const float (&tint)[3])
    {
      Picture picture;
      if (!pixels.width)
        return picture;
      picture.width = pixels.width;
      picture.height = pixels.height;
      std::copy(tint, tint + 3, picture.tint);
      glGenTextures(1, &picture.texture);
      glBindTexture(GL_TEXTURE_2D, picture.texture);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
      glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
      glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, pixels.width, pixels.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.rgba.data());
      glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
      glBindTexture(GL_TEXTURE_2D, 0);
      return picture;
    }
  }

  const Picture *Small(const std::string &set)
  {
    const auto known = s_small.find(set);
    if (known != s_small.end())
      return &known->second;
    if (s_asked.insert(set).second)
    {
      Start();
      std::lock_guard<std::mutex> lock(s_mutex);
      s_smallWanted.push_back(set);
      s_wake.notify_one();
    }
    return nullptr;
  }

  const Picture *Large(const std::string &set)
  {
    const auto known = s_large.find(set);
    if (known != s_large.end())
      return &known->second;
    Start();
    std::lock_guard<std::mutex> lock(s_mutex);
    for (const Result &result : s_results)
    {
      if (result.withLarge && result.set == set)
        return nullptr;           // the next Update() has it
    }
    if (s_largeRead == set)
      s_largeWanted.clear();
    else if (s_largeWanted != set)
    {
      s_largeWanted = set;
      s_wake.notify_one();
    }
    return nullptr;
  }

  void Update()
  {
    std::deque<Result> results;
    {
      std::lock_guard<std::mutex> lock(s_mutex);
      results.swap(s_results);
      if (!results.empty())
        s_wake.notify_one();
    }
    for (Result &result : results)
    {
      s_asked.erase(result.set);
      if (!s_small.count(result.set))
        s_small[result.set] = Upload(result.small_, result.tint);
      if (!result.withLarge || s_large.count(result.set))
        continue;
      s_large[result.set] = Upload(result.large, result.tint);
      s_largeOrder.push_back(result.set);
      if (s_largeOrder.size() > kLargeKept)
      {
        const auto old = s_large.find(s_largeOrder.front());
        if (old->second.texture)
          glDeleteTextures(1, &old->second.texture);
        s_large.erase(old);
        s_largeOrder.pop_front();
      }
    }
  }

  void Stop()
  {
    if (s_thread.joinable())
    {
      {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_quit = true;
      }
      s_wake.notify_one();
      s_thread.join();
    }
    s_smallWanted.clear();
    s_largeWanted.clear();
    s_largeRead.clear();
    s_results.clear();
    s_asked.clear();
    s_largeOrder.clear();
    for (auto *pictures : { &s_small, &s_large })
    {
      for (const auto &picture : *pictures)
      {
        if (picture.second.texture)
          glDeleteTextures(1, &picture.second.texture);
      }
      pictures->clear();
    }
  }
}

#endif // __SWITCH2__
