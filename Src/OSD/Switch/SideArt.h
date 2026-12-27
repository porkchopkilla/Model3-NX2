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
 * SideArt.h
 *
 * Artwork in the two black bars beside a game's 4:3 picture:
 *
 * - a picture of the player's own from the folder Bezels: scud.png, or with the
 *   title of the game, or default.png for all that have none
 * - else the game's cover
 * - else a design that comes with this program (SidePicture)
 *
 * It is only ever drawn beside the game, never over it. In widescreen or
 * stretched to 16:9 there are no bars, and nothing is drawn.
 */

#ifndef INCLUDED_SIDEART_H
#define INCLUDED_SIDEART_H

#ifdef __SWITCH2__

#include "SidePicture.h"
#include "Game.h"
#include "Util/NewConfig.h"
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace SideArt
{
  constexpr const char *kSetting = "SideArtwork";
  enum Kind { Off, Automatic, WholeCover, FilledCover, Design, KindCount };

  void AddSettings(Util::Config::Node *config);
  Kind Get(const Util::Config::Node &config);
  // The picture has bars beside it with these settings
  bool HasRoom(const Util::Config::Node &config);

  // At the start of a game: finds its pictures and reads what will be needed.
  // Without OpenGL, so any thread can do it.
  void Find(const Util::Config::Node &config, const Game &game, const std::map<std::string, Game> &games);

  // Makes the pictures if there are none yet, or a setting or the size has
  // changed. False if there is nothing to draw.
  bool Prepare(const Util::Config::Node &config, const SidePicture::Layout &layout);

  // Draws beside the game, on the window, after Prepare(). The state of OpenGL
  // is as before afterwards.
  void Draw(const Util::Config::Node &config, const SidePicture::Layout &layout);

  // For another screen than the window (GameShare), without OpenGL: a whole
  // picture of layout.width x layout.height, the highest line first, four bytes
  // for each pixel, black where the game goes. Empty if there is nothing to show.
  std::vector<uint8_t> Whole(const Util::Config::Node &config, const SidePicture::Layout &layout);

  // The OpenGL context is about to go
  void Stop();
}

#endif // __SWITCH2__
#endif // INCLUDED_SIDEART_H
