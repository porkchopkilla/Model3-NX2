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
 * TextureUploads.h
 *
 * Model3NX2 (December 2026): joins the texture uploads of a frame. A game
 * that changes scene sends hundreds of small textures, each with all its mip
 * levels, and each upload can make the graphics driver wait. Neighbours and
 * repeats go in one upload.
 *
 * That is safe because an upload copies from texture RAM, which already holds
 * everything the uploads of this frame are about to send: the texels between
 * two rectangles are sent as they are there.
 */

#ifndef INCLUDED_TEXTUREUPLOADS_H
#define INCLUDED_TEXTUREUPLOADS_H

#include <algorithm>
#include <cstdint>
#include <vector>

namespace TextureUploads
{
  struct Rect
  {
    unsigned level = 0;
    unsigned x = 0, y = 0;            // in the 2048x2048 texels of texture RAM
    unsigned width = 0, height = 0;
  };

  // Mip level n of a page starts here and is 2048 >> n by 1024 >> n
  inline unsigned LevelX(unsigned level) { return 2048 - (2048 >> level); }
  inline unsigned LevelY(unsigned level) { return 1024 - (1024 >> level); }

  // Rectangles that stay inside their level of one page can be joined.
  // Anything else goes to the renderer untouched.
  inline bool CanJoin(const Rect &r)
  {
    if (r.level > 9 || !r.width || !r.height || r.y >= 2048)
      return false;
    const unsigned y = r.y & 1023;
    return r.x >= LevelX(r.level) && r.x + r.width <= LevelX(r.level) + (2048u >> r.level) &&
           y >= LevelY(r.level) && y + r.height <= LevelY(r.level) + (1024u >> r.level);
  }

  inline uint32_t Texels(const Rect &r)
  {
    return uint32_t(r.width) * r.height;
  }

  inline Rect Union(const Rect &a, const Rect &b)
  {
    Rect u;
    u.level = a.level;
    u.x = std::min(a.x, b.x);
    u.y = std::min(a.y, b.y);
    u.width = std::max(a.x + a.width, b.x + b.width) - u.x;
    u.height = std::max(a.y + a.height, b.y + b.height) - u.y;
    return u;
  }

  // Some texels that did not change are cheaper than another upload
  inline bool WorthJoining(const Rect &a, const Rect &b, const Rect &u)
  {
    return Texels(u) <= Texels(a) + Texels(b) + std::max<uint32_t>(4096, (Texels(a) + Texels(b)) / 4);
  }

  // Joins the rectangles of `in` into `out`. out covers all of in.
  inline void Join(const std::vector<Rect> &in, std::vector<Rect> &out)
  {
    out.clear();
    for (Rect r : in)
    {
      if (!CanJoin(r))
      {
        out.push_back(r);
        continue;
      }
      // A rectangle that grew may now reach others: look again
      for (size_t i = 0; i < out.size();)
      {
        const Rect &o = out[i];
        if (o.level == r.level && (o.y >> 10) == (r.y >> 10) && CanJoin(o))
        {
          const Rect u = Union(o, r);
          if (WorthJoining(o, r, u))
          {
            const bool grew = u.x != r.x || u.y != r.y || u.width != r.width || u.height != r.height;
            r = u;
            out[i] = out.back();
            out.pop_back();
            if (grew)
              i = 0;
            continue;
          }
        }
        i++;
      }
      out.push_back(r);
    }
  }
}

#endif // INCLUDED_TEXTUREUPLOADS_H
