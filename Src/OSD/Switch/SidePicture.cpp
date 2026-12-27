/**
 ** Supermodel
 ** A Sega Model 3 Arcade Emulator.
 ** Copyright 2003-2025 The Supermodel Team
 **
 ** This file is part of Supermodel.
 **
 ** Supermodel is free software: you can redistribute it and/or modify it under
 ** the terms of the GNU General Public License as published by the Free
 ** Software Foundation, either version 3 of the License, or (at your option)
 ** any later version.
 **
 ** Supermodel is distributed in the hope that it will be useful, but WITHOUT
 ** ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 ** FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
 ** details.
 **
 ** You should have received a copy of the GNU General Public License along
 ** with Supermodel.  If not, see <http://www.gnu.org/licenses/>.
 **/

/*
 * SidePicture.cpp
 *
 * Pictures for the bars beside the game. See SidePicture.h.
 *
 * The designs are made of plain shapes, and drawn for Model3NX2. They have no
 * artwork, names or logos of the games.
 */

#include "SidePicture.h"
#include <algorithm>
#include <cmath>

namespace SidePicture
{
  namespace
  {
    constexpr float kPi = 3.14159265f;

    struct Colour
    {
      float r = 0.0f, g = 0.0f, b = 0.0f;
      Colour operator*(float f) const { return { r * f, g * f, b * f }; }
      Colour operator+(const Colour &o) const { return { r + o.r, g + o.g, b + o.b }; }
    };

    Colour Mix(const Colour &a, const Colour &b, float t) { return a * (1.0f - t) + b * t; }
    float Clamp(float v) { return std::min(std::max(v, 0.0f), 1.0f); }
    float Smooth(float from, float to, float v)
    {
      const float t = Clamp((v - from) / (to - from));
      return t * t * (3.0f - 2.0f * t);
    }
    float Fract(float v) { return v - std::floor(v); }
    Colour Hex(uint32_t c) { return { float(c >> 16 & 255) / 255.0f, float(c >> 8 & 255) / 255.0f, float(c & 255) / 255.0f }; }

    Image New(int width, int height)
    {
      Image image;
      image.width = width;
      image.height = height;
      image.pixels.assign(size_t(width) * size_t(height) * 4, 255);
      return image;
    }

    void Put(Image &image, int x, int y, const Colour &c)
    {
      uint8_t *p = &image.pixels[(size_t(y) * image.width + x) * 4];
      p[0] = uint8_t(Clamp(c.r) * 255.0f + 0.5f);
      p[1] = uint8_t(Clamp(c.g) * 255.0f + 0.5f);
      p[2] = uint8_t(Clamp(c.b) * 255.0f + 0.5f);
      p[3] = 255;
    }

    const uint8_t *At(const Image &image, int x, int y)
    {
      x = std::clamp(x, 0, image.width - 1);
      y = std::clamp(y, 0, image.height - 1);
      return &image.pixels[(size_t(y) * image.width + x) * 4];
    }

    // Between the pixels, on black where the picture is transparent
    Colour Sample(const Image &image, float x, float y)
    {
      x -= 0.5f;
      y -= 0.5f;
      const int x0 = int(std::floor(x)), y0 = int(std::floor(y));
      const float fx = x - float(x0), fy = y - float(y0);
      Colour sum;
      for (int j = 0; j < 2; j++)
      {
        for (int i = 0; i < 2; i++)
        {
          const uint8_t *p = At(image, x0 + i, y0 + j);
          const float weight = (i ? fx : 1.0f - fx) * (j ? fy : 1.0f - fy) * float(p[3]) / 255.0f / 255.0f;
          sum = sum + Colour{ float(p[0]), float(p[1]), float(p[2]) } * weight;
        }
      }
      return sum;
    }

    // sx, sy: how many pixels of the picture go into one of the screen
    Colour SampleArea(const Image &image, float x, float y, float sx, float sy)
    {
      const int nx = std::clamp(int(std::ceil(sx)), 1, 4), ny = std::clamp(int(std::ceil(sy)), 1, 4);
      Colour sum;
      for (int j = 0; j < ny; j++)
      {
        for (int i = 0; i < nx; i++)
          sum = sum + Sample(image, x + ((i + 0.5f) / nx - 0.5f) * sx, y + ((j + 0.5f) / ny - 0.5f) * sy);
      }
      return sum * (1.0f / float(nx * ny));
    }

    // The strongest colour of a picture, for the strip at the edge. One of
    // twelve hues, not the mean of all: orange and blue would come to grey.
    Colour Strongest(const Image &image)
    {
      double sums[12][4] = {};
      const int step = std::max(1, std::min(image.width, image.height) / 96);
      for (int y = 0; y < image.height; y += step)
      {
        for (int x = 0; x < image.width; x += step)
        {
          const uint8_t *p = At(image, x, y);
          const int high = std::max({ p[0], p[1], p[2] }), low = std::min({ p[0], p[1], p[2] }), range = high - low;
          if (range < 24 || p[3] < 128)
            continue;
          float hue = high == p[0] ? float(p[1] - p[2]) / range : high == p[1] ? 2.0f + float(p[2] - p[0]) / range : 4.0f + float(p[0] - p[1]) / range;
          hue = hue < 0.0f ? hue + 6.0f : hue;
          double *sum = sums[std::min(int(hue * 2.0f), 11)];
          const double weight = double(range) * range;
          for (int c = 0; c < 3; c++)
            sum[c] += p[c] * weight;
          sum[3] += weight;
        }
      }
      const double *best = sums[0];
      for (const auto &sum : sums)
        best = sum[3] > best[3] ? sum : best;
      if (best[3] <= 0.0)
        return { 0.75f, 0.75f, 0.78f };
      Colour c{ float(best[0] / best[3] / 255.0), float(best[1] / best[3] / 255.0), float(best[2] / best[3] / 255.0) };
      return c * (0.95f / std::max({ c.r, c.g, c.b, 0.01f }));
    }

    /*
     * What makes it look like a cabinet: next to the game the black plastic
     * around the tube, then a coloured strip, then the art, which lies a bit
     * lower and is in the shadow of the frame.
     * d: how far from the game, in units of the screen's height
     */
    constexpr float kFrame = 0.0140f, kStrip = 0.0042f;

    Colour Finish(const Colour &art, const Colour &strip, float d, float width, float v, float pixel)
    {
      const float outer = width - d;                  // from the edge of the screen
      Colour c = art;
      c = c * (1.0f - 0.55f * std::exp(-(d - kFrame - kStrip) / 0.012f));               // shadow of the frame
      c = c * (1.0f - 0.30f * std::exp(-outer / 0.030f));                               // towards the edge of the screen
      c = c * (1.0f - 0.22f * std::pow(std::fabs(v * 2.0f - 1.0f), 4.0f));
      const float middle = (d - kFrame) / kStrip;     // 0 to 1 across the strip
      const Colour rounded = strip * (0.55f + 0.45f * std::sin(Clamp(middle) * kPi)) + Colour{ 1, 1, 1 } * (0.22f * std::exp(-std::pow((middle - 0.38f) / 0.16f, 2.0f)));
      c = Mix(rounded, c, Clamp((d - kFrame - kStrip) / pixel + 0.5f));
      const float in = d / kFrame;
      const float light = 0.012f + 0.075f * Smooth(0.15f, 0.95f, in) - 0.05f * Smooth(0.86f, 1.0f, in);
      c = Mix(Colour{ light, light, light * 1.06f }, c, Clamp((d - kFrame) / pixel + 0.5f));
      return c;
    }

    // art(x, y) for each pixel of a bar; dither against bands in the gradients
    template <typename Art>
    Image Bar(const Layout &layout, bool left, const Colour &strip, Art art)
    {
      const int width = left ? layout.Left() : layout.Right();
      Image image = New(width, layout.height);
      const float unit = 1.0f / float(layout.height);
      for (int y = 0; y < layout.height; y++)
      {
        for (int x = 0; x < width; x++)
        {
          const float d = (left ? float(width - x) - 0.5f : float(x) + 0.5f) * unit;
          Colour c = Finish(art(x, y), strip, d, float(width) * unit, (float(y) + 0.5f) * unit, unit);
          const float noise = (float(((x * 7 + y * 13) ^ (x * 3 + y * 5)) & 7) - 3.5f) / 8.0f / 255.0f;
          Put(image, x, y, c + Colour{ noise, noise, noise });
        }
      }
      return image;
    }

    /******************************************************************************
     Bezels
    ******************************************************************************/

    struct Hole { bool found = false; float left = 0, top = 0, right = 0, bottom = 0; };

    // From the middle outwards, while it is transparent, or while it is black
    Hole FindHole(const Image &image)
    {
      const int w = image.width, h = image.height;
      for (const bool transparent : { true, false })
      {
        const auto open = [&](int x, int y) {
          const uint8_t *p = At(image, x, y);
          return transparent ? p[3] < 128 : p[3] >= 128 && std::max({ p[0], p[1], p[2] }) < 20;
        };
        if (!open(w / 2, h / 2))
          continue;
        // The widest of several lines: something may stand in front of the edge
        int left = w / 2, right = w / 2, top = h / 2, bottom = h / 2;
        for (const float at : { 0.3f, 0.4f, 0.5f, 0.6f, 0.7f })
        {
          const int x = int(float(w) * at), y = int(float(h) * at);
          if (open(w / 2, y))
          {
            int a = w / 2, b = w / 2;
            while (a > 0 && open(a - 1, y)) a--;
            while (b < w - 1 && open(b + 1, y)) b++;
            left = std::min(left, a);
            right = std::max(right, b);
          }
          if (open(x, h / 2))
          {
            int a = h / 2, b = h / 2;
            while (a > 0 && open(x, a - 1)) a--;
            while (b < h - 1 && open(x, b + 1)) b++;
            top = std::min(top, a);
            bottom = std::max(bottom, b);
          }
        }
        const float across = float(right + 1 - left) / float(w), down = float(bottom + 1 - top) / float(h);
        if (across < 0.35f || down < 0.5f || left < w / 50 || right > w - w / 50)
          continue;
        return { true, float(left), float(top), float(right + 1), float(bottom + 1) };
      }
      return {};
    }

    // As high as the screen, or wider if it is too narrow for both bars
    struct Fit { float scale, top; };
    Fit Cover(const Image &image, const Layout &layout)
    {
      const float scale = std::max(float(layout.height) / float(image.height), float(layout.Left() + layout.Right()) / float(image.width));
      return { scale, (float(image.height) * scale - float(layout.height)) * 0.5f };
    }
  }

  void Reduce(Image &image, int width, int height)
  {
    while (image.width >= width * 2 && image.height >= height * 2 && image.width > 1 && image.height > 1)
    {
      const int w = image.width / 2, h = image.height / 2;
      for (int y = 0; y < h; y++)
      {
        for (int x = 0; x < w; x++)
        {
          const uint8_t *a = &image.pixels[(size_t(y) * 2 * image.width + x * 2) * 4], *b = a + size_t(image.width) * 4;
          uint8_t *to = &image.pixels[(size_t(y) * w + x) * 4];
          for (int c = 0; c < 4; c++)
            to[c] = uint8_t((a[c] + a[c + 4] + b[c] + b[c + 4] + 2) / 4);
        }
      }
      image.width = w;
      image.height = h;
      image.pixels.resize(size_t(w) * h * 4);
    }
  }

  Pair FromBezel(const Image &bezel, const Layout &layout)
  {
    const Hole hole = FindHole(bezel);
    if (!hole.found)
    {
      // A poster behind the game
      const Fit fit = Cover(bezel, layout);
      const Colour strip = Strongest(bezel);
      const float s = 1.0f / fit.scale, width = float(bezel.width);
      return {
        Bar(layout, true, strip, [&](int x, int y) { return SampleArea(bezel, (x + 0.5f) * s, (y + 0.5f + fit.top) * s, s, s); }),
        Bar(layout, false, strip, [&](int x, int y) { return SampleArea(bezel, width - (layout.Right() - x - 0.5f) * s, (y + 0.5f + fit.top) * s, s, s); })
      };
    }

    // The hole gets the height of the game. What is too wide then is cut off at
    // the edge of the screen, what is too narrow is pulled as far as it. With
    // only a thin frame above and below, the art keeps its full height: the
    // frame is black there, and logos often stand near the edge.
    const float thin = float(bezel.height) * 0.06f;
    const bool whole = hole.top <= thin && float(bezel.height) - hole.bottom <= thin;
    const float down = whole ? float(bezel.height) / float(layout.height) : (hole.bottom - hole.top) / float(layout.h);
    Pair pair;
    for (const bool left : { true, false })
    {
      const int width = left ? layout.Left() : layout.Right();
      const float there = left ? hole.left : float(bezel.width) - hole.right;
      const float across = std::min(down, there / float(width));
      Image image = New(width, layout.height);
      for (int y = 0; y < layout.height; y++)
      {
        const float v = whole ? (float(y) + 0.5f) * down : hole.top + (float(y - layout.y) + 0.5f) * down;
        for (int x = 0; x < width; x++)
        {
          const float d = left ? float(width - x) - 0.5f : float(x) + 0.5f;       // from the game
          Put(image, x, y, SampleArea(bezel, left ? hole.left - d * across : hole.right + d * across, v, across, down));
        }
      }
      (left ? pair.left : pair.right) = std::move(image);
    }
    return pair;
  }

  Pair FromCover(const Image &cover, const Layout &layout, bool whole)
  {
    const Colour strip = Strongest(cover);
    const Fit fit = Cover(cover, layout);
    const float s = 1.0f / fit.scale, width = float(cover.width), unit = 1.0f / float(layout.height);
    if (!whole)
    {
      return {
        Bar(layout, true, strip, [&](int x, int y) { return SampleArea(cover, (x + 0.5f) * s, (y + 0.5f + fit.top) * s, s, s); }),
        Bar(layout, false, strip, [&](int x, int y) { return SampleArea(cover, width - (layout.Right() - x - 0.5f) * s, (y + 0.5f + fit.top) * s, s, s); })
      };
    }

    // Behind it the same cover out of focus: made very small, then large
    Image small = New(12, 16);
    for (int y = 0; y < small.height; y++)
    {
      for (int x = 0; x < small.width; x++)
      {
        Colour sum;
        for (int j = 0; j < 8; j++)
        {
          for (int i = 0; i < 8; i++)
            sum = sum + Sample(cover, (x + (i + 0.5f) / 8.0f) / small.width * cover.width, (y + (j + 0.5f) / 8.0f) / small.height * cover.height);
        }
        Put(small, x, y, sum * (1.0f / 64.0f));
      }
    }
    const auto soft = [&](float u, float v) {
      // Rounded steps between the few pixels, instead of straight ones
      const auto round = [](float a) { const float b = a - 0.5f, f = Fract(b); return std::floor(b) + f * f * (3.0f - 2.0f * f) + 0.5f; };
      return Sample(small, round(u * small.width), round(v * small.height));
    };
    const auto bar = [&](bool left) {
      const float wide = float(left ? layout.Left() : layout.Right()) * unit, inner = wide - kFrame - kStrip;
      const float margin = inner * 0.075f;
      float w = inner - margin * 2.0f, h = w * cover.height / cover.width;
      const float most = 0.80f;
      if (h > most)
      {
        w *= most / h;
        h = most;
      }
      const float cx = left ? inner * 0.5f : wide - inner * 0.5f, radius = 0.007f;
      return Bar(layout, left, strip, [=, &soft, &cover](int px, int py) {
        const float x = (px + 0.5f) * unit, y = (py + 0.5f) * unit;
        Colour c = soft(left ? x / wide * 0.5f : 0.5f + x / wide * 0.5f, y) * 0.80f;
        const auto distance = [&](float dy) {
          const float qx = std::fabs(x - cx) - w * 0.5f + radius, qy = std::fabs(y - 0.5f - dy) - h * 0.5f + radius;
          return std::hypot(std::max(qx, 0.0f), std::max(qy, 0.0f)) + std::min(std::max(qx, qy), 0.0f) - radius;
        };
        const float shadow = distance(0.006f);
        c = c * (1.0f - 0.60f * std::exp(-std::max(shadow, 0.0f) / 0.014f));
        const float edge = distance(0.0f);
        if (edge < unit)
        {
          const float step = cover.width / (w / unit);
          const Colour picture = SampleArea(cover, (x - cx + w * 0.5f) / w * cover.width, (y - 0.5f + h * 0.5f) / h * cover.height, step, step);
          c = Mix(picture, c, Clamp(edge / unit + 0.5f));
        }
        return c;
      });
    };
    return { bar(true), bar(false) };
  }

  /******************************************************************************
   Designs
  ******************************************************************************/

  namespace
  {
    enum class Motif { Road, Target, Burst, Waves, Pitch, Peaks, Beams, Carpet };

    // Dark, main, second, light
    struct Look { const char *set; Motif motif; uint32_t colours[4]; };
    const Look kLooks[] =
    {
      { "scud",     Motif::Road,   { 0x14061f, 0xe3202b, 0xff8a1c, 0xffe9c9 } },
      { "scudplus", Motif::Road,   { 0x04132b, 0x1a63e0, 0x19c3e6, 0xe8faff } },
      { "daytona2", Motif::Road,   { 0x06123a, 0x1c50d8, 0xf0342c, 0xfff2d8 } },
      { "dayto2pe", Motif::Road,   { 0x1a0528, 0x8b1fd6, 0xffb01f, 0xfff4d4 } },
      { "dirtdvls", Motif::Road,   { 0x1d0d04, 0xb8501a, 0xf2b01e, 0xffeed0 } },
      { "srally2",  Motif::Road,   { 0x04211a, 0x0f8f63, 0xf4c21c, 0xf5fff0 } },
      { "lemans24", Motif::Road,   { 0x080c26, 0x2747b8, 0xd9dde8, 0xffffff } },
      { "harley",   Motif::Road,   { 0x120a08, 0xd45a12, 0x8a8f98, 0xffe2c0 } },
      { "eca",      Motif::Road,   { 0x230409, 0xd31c2e, 0xf4f4f6, 0xffffff } },
      { "lamachin", Motif::Target, { 0x0b0f2a, 0x3056d8, 0xff5a1f, 0xffe7b8 } },
      { "lostwsga", Motif::Target, { 0x07190c, 0x2f8a34, 0xe5a51d, 0xfbf3c8 } },
      { "oceanhun", Motif::Waves,  { 0x021a2e, 0x0c6ea3, 0x18c7b8, 0xdffcf2 } },
      { "bassdx",   Motif::Waves,  { 0x06213a, 0x1c7fc4, 0x58c94a, 0xf2ffe0 } },
      { "getbass",  Motif::Waves,  { 0x06213a, 0x1c7fc4, 0x58c94a, 0xf2ffe0 } },
      { "skichamp", Motif::Peaks,  { 0x0a1c48, 0x3a86e0, 0xf0487a, 0xf6fbff } },
      { "swtrilgy", Motif::Beams,  { 0x04050f, 0x2b7de0, 0xe8412c, 0xe6f2ff } },
      { "von2",     Motif::Beams,  { 0x100626, 0x7a35e6, 0x18d8c8, 0xf0eaff } },
      { "vf3",      Motif::Burst,  { 0x180410, 0xc21f3a, 0xf2a01c, 0xffeccc } },
      { "vf3tb",    Motif::Burst,  { 0x060c28, 0x2a52d0, 0xf2a01c, 0xffeccc } },
      { "fvipers2", Motif::Burst,  { 0x0b1a08, 0x4aa81f, 0xf4d21c, 0xfbffd8 } },
      { "spikeout", Motif::Burst,  { 0x14052a, 0x7f27cc, 0xff4b2e, 0xffe6d0 } },
      { "spikeofe", Motif::Burst,  { 0x1f0508, 0xc92a1c, 0xffb21c, 0xfff0d0 } },
      { "vs2",      Motif::Pitch,  { 0x05200f, 0x1a8a3c, 0x2a6fe0, 0xf4fff4 } },
      { "vs298",    Motif::Pitch,  { 0x05200f, 0x1a8a3c, 0xe0a020, 0xf4fff4 } },
      { "vs299",    Motif::Pitch,  { 0x051e20, 0x12857a, 0xe8482c, 0xf4fff4 } },
      { "vs2v991",  Motif::Pitch,  { 0x051e20, 0x12857a, 0xe8482c, 0xf4fff4 } },
      { "",         Motif::Carpet, { 0x0d0724, 0xe0287c, 0x1cc4e0, 0xffd32a } },
    };

    float Random(int a, int b = 0)
    {
      uint32_t n = uint32_t(a) * 374761393u + uint32_t(b) * 668265263u;
      n = (n ^ (n >> 13)) * 1274126177u;
      return float((n ^ (n >> 16)) & 0xffff) / 65535.0f;
    }

    float Segment(float x, float y, float ax, float ay, float bx, float by)
    {
      const float dx = bx - ax, dy = by - ay;
      const float t = Clamp(((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy));
      return std::hypot(x - ax - dx * t, y - ay - dy * t);
    }

    // Small things are looked at only where they are
    bool Far(float dx, float dy, float size) { return std::fabs(dx) > size || std::fabs(dy) > size; }

    // x: from the edge of the screen towards the game, 0 to wide (about 0.24);
    // y: 0 to 1 from the top; e: one pixel
    Colour Design(const Look &look, float x, float y, float wide, float e)
    {
      const Colour dark = Hex(look.colours[0]), main = Hex(look.colours[1]), second = Hex(look.colours[2]), light = Hex(look.colours[3]);
      const auto fill = [&](Colour &c, const Colour &with, float distance, float strength = 1.0f) {
        c = Mix(c, with, Clamp(0.5f - distance / e) * strength);
      };
      Colour c;
      switch (look.motif)
      {
      case Motif::Road:
      {
        c = Mix(dark, main * 0.55f, Smooth(0.15f, 1.05f, y));
        // Stripes that climb towards the game
        const float across = (x * 0.93f + y * 0.37f) / 0.93f;       // 0 at the top outside
        struct Stripe { float at, half; int colour; };
        static const Stripe stripes[] = { { 0.120f, 0.004f, 1 }, { 0.172f, 0.030f, 0 }, { 0.222f, 0.006f, 2 }, { 0.262f, 0.018f, 1 }, { 0.300f, 0.004f, 0 },
                                          { 0.380f, 0.044f, 0 }, { 0.440f, 0.005f, 2 }, { 0.468f, 0.012f, 1 } };
        for (const Stripe &s : stripes)
        {
          const Colour with = s.colour == 0 ? main : s.colour == 1 ? second : light;
          fill(c, with * (0.72f + 0.38f * (1.0f - y)), std::fabs(across - s.at) - s.half);
        }
        // A chequered flag at the foot, that fades out upwards
        const float size = 0.0305f, u = (x * 0.93f + y * 0.37f) / size, v = (y * 0.93f - x * 0.37f) / size;
        const float a = std::fabs(Fract(u * 0.5f) - 0.5f) * 2.0f - 0.5f, b = std::fabs(Fract(v * 0.5f) - 0.5f) * 2.0f - 0.5f;
        const float soft = e / size * 1.0f;
        const float square = Clamp(a / soft + 0.5f) * Clamp(b / soft + 0.5f) + Clamp(0.5f - a / soft) * Clamp(0.5f - b / soft);
        const float there = Smooth(0.60f, 0.96f, y + x * 0.25f);
        c = Mix(c, Mix(dark * 0.5f, light, square), there * 0.94f);
        break;
      }
      case Motif::Target:
      {
        const float cx = wide * 0.44f, cy = 0.385f, dx = x - cx, dy = y - cy, r = std::hypot(dx, dy);
        const float turn = Fract(std::atan2(dy, dx) / (2.0f * kPi) * 14.0f);
        const float edge = (std::fabs(turn - 0.5f) - 0.25f) * r * 2.0f * kPi / 14.0f;
        c = Mix(main * 0.62f, dark, Smooth(0.05f, 0.62f, r));
        c = Mix(c, Mix(main, dark, Smooth(0.08f, 0.60f, r)), Clamp(0.5f - edge / e));
        for (const float ring : { 0.092f, 0.060f })
          fill(c, ring > 0.08f ? second : light, std::fabs(r - ring) - (ring > 0.08f ? 0.0075f : 0.0028f));
        fill(c, second, r - 0.010f);
        for (int k = 0; k < 4; k++)
        {
          const float ax = k == 0 ? 1.0f : k == 1 ? -1.0f : 0.0f, ay = k == 2 ? 1.0f : k == 3 ? -1.0f : 0.0f;
          fill(c, light, Segment(dx, dy, ax * 0.030f, ay * 0.030f, ax * 0.112f, ay * 0.112f) - 0.0026f);
        }
        // Holes of shots, below
        for (int i = 0; i < 9; i++)
        {
          const float hx = wide * (0.10f + 0.76f * Random(i, 5)), hy = 0.60f + 0.38f * (float(i) + 0.6f * Random(i, 6)) / 9.0f, size = 0.007f + 0.009f * Random(i, 7);
          if (Far(x - hx, y - hy, size * 2.2f + e))
            continue;
          const float d = std::hypot(x - hx, y - hy), angle = std::atan2(y - hy, x - hx);
          const float star = size * (1.0f + 0.42f * std::sin(angle * 7.0f + float(i) * 1.7f) * std::sin(angle * 3.0f + float(i)));
          fill(c, i % 3 == 0 ? second : light, d - star * 1.45f, 0.85f);
          fill(c, dark * 0.4f, d - star * 0.85f);
        }
        break;
      }
      case Motif::Burst:
      {
        c = Mix(main * 0.95f, dark, Smooth(0.0f, 0.95f, y));
        // Dots that get smaller, as in a printed picture
        const float size = 0.0215f, u = (x * 0.866f + y * 0.5f) / size, v = (y * 0.866f - x * 0.5f) / size;
        const float px = (Fract(u) - 0.5f) * size, py = (Fract(v) - 0.5f) * size;
        fill(c, second, std::hypot(px, py) - size * 0.60f * (1.0f - Smooth(0.0f, 0.62f, y)));
        const float back = std::hypot(px, py) - size * 0.58f * Smooth(0.55f, 1.0f, y);
        fill(c, main, back);
        // Lightning from top to bottom
        static const float bolt[][2] = { { 0.78f, -0.02f }, { 0.36f, 0.300f }, { 0.62f, 0.318f }, { 0.24f, 0.600f }, { 0.52f, 0.622f }, { 0.10f, 1.02f } };
        float d = 1.0f;
        for (int i = 0; i + 1 < 6; i++)
        {
          const float width = 0.0165f * (1.0f - 0.55f * y);
          d = std::min(d, Segment(x, y, bolt[i][0] * wide, bolt[i][1], bolt[i + 1][0] * wide, bolt[i + 1][1]) - width);
        }
        fill(c, dark * 0.45f, d - 0.0115f);
        fill(c, second, d - 0.0045f);
        fill(c, light, d);
        break;
      }
      case Motif::Waves:
      {
        c = Mix(main * 1.1f, dark, Smooth(0.0f, 1.0f, y));
        // Light from above
        const float beam = std::sin((x + y * 0.22f) * 62.0f) * std::sin((x + y * 0.22f) * 23.0f + 1.0f);
        c = c + light * (0.16f * Clamp(beam) * (1.0f - Smooth(0.0f, 0.55f, y)));
        for (int i = 0; i < 6; i++)
        {
          const float base = 0.30f + 0.125f * float(i), line = base + 0.014f * std::sin(x * (24.0f + 3.0f * float(i)) + float(i) * 1.9f) + 0.007f * std::sin(x * 51.0f + float(i) * 0.7f);
          const Colour with = Mix(Mix(second, main, float(i % 2)), dark, 0.10f + 0.135f * float(i));
          fill(c, with, line - y);
          fill(c, Mix(light, with, 0.30f + 0.10f * float(i)), std::fabs(y - line - 0.0022f) - 0.0022f);
        }
        for (int i = 0; i < 16; i++)
        {
          const float bx = wide * (0.08f + 0.80f * Random(i, 1)), by = 0.10f + 0.86f * Random(i, 2), size = 0.004f + 0.012f * Random(i, 3) * Random(i, 4);
          if (Far(x - bx, y - by, size + 0.0012f + e))
            continue;
          const float d = std::hypot(x - bx, y - by);
          fill(c, light, std::fabs(d - size) - 0.0011f, 0.75f);
          fill(c, light, std::hypot(x - bx + size * 0.35f, y - by + size * 0.35f) - size * 0.18f, 0.9f);
        }
        break;
      }
      case Motif::Pitch:
      {
        const float size = 0.040f;                    // hexagons, as on a ball and in a net
        const float qx = x / size, qy = y / size * 1.1547f;
        const auto hexagon = [&](float &hx, float &hy, int &ix, int &iy) {
          // The nearer of two grids of centres
          const float ax = std::round(qx), ay = std::round(qy / 2.0f / 1.0f) * 2.0f, bx = std::floor(qx) + 0.5f, by = std::floor(qy / 2.0f) * 2.0f + 1.0f;
          const float da = std::pow(qx - ax, 2.0f) + std::pow((qy - ay) * 0.866f, 2.0f), db = std::pow(qx - bx, 2.0f) + std::pow((qy - by) * 0.866f, 2.0f);
          const bool first = da < db;
          hx = qx - (first ? ax : bx);
          hy = (qy - (first ? ay : by)) * 0.866f;
          ix = int(std::lround((first ? ax : bx) * 2.0f));
          iy = int(std::lround(first ? ay : by));
        };
        float hx, hy;
        int ix, iy;
        hexagon(hx, hy, ix, iy);
        const float d = std::max(std::fabs(hx), std::fabs(hx) * 0.5f + std::fabs(hy) * 0.866f) - 0.5f;
        c = Mix(main, dark, Smooth(0.0f, 1.05f, y));
        const float chance = Random(ix, iy);
        Colour cell = Mix(c, light, 0.05f + 0.10f * Random(iy, ix));
        if (chance > 0.80f)
          cell = Mix(second, dark, 0.45f * y);
        else if (chance > 0.70f)
          cell = Mix(light, main, 0.25f + 0.55f * y);
        fill(c, cell, (d + 0.055f) * size);
        break;
      }
      case Motif::Peaks:
      {
        c = Mix(dark, main, Smooth(0.0f, 0.62f, y));
        const float sun = std::hypot(x - wide * 0.60f, y - 0.215f);
        fill(c, second, sun - 0.062f);
        for (int i = 0; i < 4; i++)
          fill(c, Mix(dark, main, 0.40f), std::max(std::fabs(y - 0.222f - 0.0135f * float(i)) - 0.0012f - 0.0009f * float(i), sun - 0.063f));
        for (int i = 0; i < 4; i++)
        {
          const float base = 0.42f + 0.150f * float(i);
          float top = 2.0f, snow = 2.0f;
          for (int k = -1; k < 4; k++)
          {
            const float at = (float(k) + 0.25f + 0.5f * Random(i, k + 9)) * 0.105f, peak = base - 0.055f + 0.060f * Random(k + 3, i);
            const float slope = peak + std::fabs(x - at) * (1.45f + 0.5f * Random(i + 4, k + 2));
            if (slope < top)
            {
              top = slope;
              snow = peak + 0.048f + 0.012f * std::fabs(Fract(x * 34.0f) - 0.5f) * 2.0f;
            }
          }
          const Colour rock = Mix(main, dark, 0.25f + 0.2f * float(i));
          fill(c, rock, (top - y) * 0.6f);
          fill(c, Mix(light, main, 0.10f * float(i)), std::max((top - y) * 0.6f, y - snow));
        }
        for (int i = 0; i < 34; i++)
        {
          const float fx = x - wide * Random(i, 21), fy = y - Random(i, 22);
          if (!Far(fx, fy, 0.0038f + e))
            fill(c, light, std::hypot(fx, fy) - 0.0012f - 0.0026f * Random(i, 23), 0.85f);
        }
        break;
      }
      case Motif::Beams:
      {
        // Stars, and a planet at the foot
        c = Mix(dark, main * 0.16f, Smooth(0.20f, 0.90f, y));
        for (int i = 0; i < 90; i++)
        {
          const float sx = x - wide * Random(i, 31), sy = y - Random(i, 32);
          if (Far(sx, sy, 0.0022f + e))
            continue;
          const float size = 0.0006f + 0.0016f * std::pow(Random(i, 33), 3.0f);
          c = c + light * ((0.35f + 0.65f * Random(i, 34)) * Clamp(0.5f + (size - std::hypot(sx, sy)) / e));
        }
        const float ground = std::hypot(x - wide * 1.15f, y - 1.16f) - 0.36f;
        c = c + main * (0.75f * std::exp(-std::max(ground, 0.0f) / 0.020f));
        const float inside = Clamp(-ground / 0.16f);
        const float band = 0.5f + 0.5f * std::sin((y + 0.30f * x) * 88.0f + 3.0f * std::sin(x * 21.0f));
        fill(c, Mix(Mix(light, main, Smooth(0.0f, 0.16f, inside)), dark, Smooth(0.10f, 1.0f, inside) * 0.92f) * (0.86f + 0.14f * band), ground);
        // Rays towards the game
        for (int i = 0; i < 5; i++)
        {
          const float ay = 0.10f + 0.145f * float(i) + 0.04f * Random(i, 41), from = wide * (0.05f + 0.30f * Random(i, 42)), length = wide * (0.34f + 0.36f * Random(i, 43));
          const float slope = -0.42f, d = Segment(x, y, from, ay, from + length, ay + length * slope);
          if (d > 0.07f)
            continue;
          const Colour with = i % 3 == 1 ? second : main;
          c = c + with * (0.75f * std::exp(-std::max(d - 0.0018f, 0.0f) / 0.0085f));
          fill(c, Mix(with, light, 0.85f), d - 0.0020f);
        }
        break;
      }
      case Motif::Carpet:
      {
        c = dark;
        const float size = 0.062f;
        const int gx = int(std::floor(x / size)), gy = int(std::floor(y / size));
        for (int j = gy - 1; j <= gy + 1; j++)
        {
          for (int i = gx - 1; i <= gx + 1; i++)
          {
            const float dx = x - (float(i) + 0.25f + 0.5f * Random(i, j * 5 + 1)) * size, dy = y - (float(j) + 0.25f + 0.5f * Random(i, j * 5 + 2)) * size;
            if (Far(dx, dy, size * 0.75f))
              continue;
            const float turn = Random(i, j * 5 + 3) * 2.0f * kPi, px = dx * std::cos(turn) + dy * std::sin(turn), py = dy * std::cos(turn) - dx * std::sin(turn);
            const int shape = int(Random(i, j * 5 + 4) * 4.99f), colour = int(Random(j, i * 5 + 1) * 2.99f);
            const Colour with = colour == 0 ? main : colour == 1 ? second : light;
            const float s = size * 0.24f;
            float d = 1.0f;
            if (shape == 0)
              d = std::fabs(std::hypot(px, py) - s) - 0.0024f;
            else if (shape == 1)
              d = std::max(std::fabs(px) * 0.866f + py * 0.5f, -py) - s * 0.6f;
            else if (shape == 2)
              d = std::fabs(py - 0.35f * s * std::sin(px / s * 4.4f)) * 0.7f + std::max(std::fabs(px) - s * 1.5f, 0.0f) - 0.0022f;
            else if (shape == 3)
              d = std::min(std::max(std::fabs(px) - s, std::fabs(py) - s * 0.26f), std::max(std::fabs(py) - s, std::fabs(px) - s * 0.26f));
            else
              d = std::hypot(px, py) - s * 0.42f;
            c = c + with * (0.16f * std::exp(-std::max(d, 0.0f) / 0.008f));
            fill(c, with, d);
          }
        }
        break;
      }
      }
      return c;
    }
  }

  Pair FromDesign(const std::string &set, const std::string &parent, const Layout &layout)
  {
    const auto find = [](const std::string &name) {
      return std::find_if(std::begin(kLooks), std::end(kLooks), [&](const Look &l) { return name == l.set; });
    };
    // vs299a, vs29915: the longest name that it begins with
    const auto begins = [](const std::string &name) {
      const Look *best = nullptr;
      for (const Look &l : kLooks)
      {
        const std::string s = l.set;
        if (!s.empty() && name.compare(0, s.size(), s) == 0 && (!best || s.size() > std::string(best->set).size()))
          best = &l;
      }
      return best;
    };
    const Look *look = find(set);
    if (look == std::end(kLooks))
      look = begins(set);
    if (!look && !parent.empty())
      look = find(parent) != std::end(kLooks) ? find(parent) : begins(parent);
    if (!look)
      look = std::end(kLooks) - 1;

    // The right side is the left one in a mirror
    const float unit = 1.0f / float(layout.height), wide = float(layout.Left()) * unit;
    Pair pair;
    pair.left = Bar(layout, true, Hex(look->colours[2]), [&](int x, int y) { return Design(*look, (x + 0.5f) * unit, (y + 0.5f) * unit, wide, unit); });
    const int width = layout.Right();
    pair.right = New(width, layout.height);
    for (int y = 0; y < layout.height; y++)
    {
      for (int x = 0; x < width; x++)
        std::copy_n(At(pair.left, layout.Left() - 1 - x, y), 4, &pair.right.pixels[(size_t(y) * width + x) * 4]);
    }
    return pair;
  }
}
