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
 * SidePicture.h
 *
 * Makes the pictures for the two black bars beside a game's 4:3 picture, like
 * the side art of a cabinet. No files and no OpenGL in here: SideArt has those.
 */

#ifndef INCLUDED_SIDEPICTURE_H
#define INCLUDED_SIDEPICTURE_H

#include <cstdint>
#include <string>
#include <vector>

namespace SidePicture
{
  // Four bytes for each pixel, red first, from the top left
  struct Image
  {
    int width = 0, height = 0;
    std::vector<uint8_t> pixels;
    bool Empty() const { return pixels.empty(); }
  };

  // Where the game's picture is on the screen, from the top left
  struct Layout
  {
    int width = 0, height = 0;                    // of the screen
    int x = 0, y = 0, w = 0, h = 0;               // of the game
    int Left() const { return x; }
    int Right() const { return width - x - w; }
    // Bars that are worth a picture. There are none in widescreen.
    bool HasBars() const { return Left() >= width / 40 && Right() >= width / 40 && h > 0; }
    bool operator==(const Layout &o) const { return width == o.width && height == o.height && x == o.x && y == o.y && w == o.w && h == o.h; }
  };

  // The left bar and the right one, each as high as the screen
  struct Pair { Image left, right; };

  // A bezel for a 16:9 screen, with a transparent or black hole in the middle.
  // The edges of the hole are laid on the edges of the game, whatever size it
  // was made for. Without a hole it lies behind the game like a poster.
  Pair FromBezel(const Image &bezel, const Layout &layout);

  // Filled: the left part of the cover on the left, the right part on the
  // right, as high as the screen. Whole: the cover on each side, with its own
  // colours behind it.
  Pair FromCover(const Image &cover, const Layout &layout, bool whole);

  // Drawn here, to suit the kind of game. set: of the game or its parent
  Pair FromDesign(const std::string &set, const std::string &parent, const Layout &layout);

  // Smaller by whole halves, until it is not much larger than needed
  void Reduce(Image &image, int width, int height);
}

#endif  // INCLUDED_SIDEPICTURE_H
