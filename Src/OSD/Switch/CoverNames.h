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
 * CoverNames.h
 *
 * The game list looks for a cover by the name of the ROM set, dirtdvls.png.
 * romM2NX puts covers there by the title of the game, "Dirt Devils.png". This
 * finds out which game a title is, and gives the picture the name the list looks
 * for.
 */

#ifndef INCLUDED_COVERNAMES_H
#define INCLUDED_COVERNAMES_H

#include "Game.h"
#include <map>
#include <set>
#include <string>
#include <vector>

namespace CoverNames
{
  // The setting, in the General tab
  constexpr const char *kSetting = "RenameCovers";

  struct Result
  {
    int renamed = 0;                  // pictures that have a new name
    std::vector<std::string> unknown; // pictures that fit no game, and stay as they are
    std::vector<std::string> webp;    // pictures of a kind that cannot be shown
    std::vector<std::string> failed;  // could not be renamed
  };

  // The names a picture with this name (without ".png") has to have, so that it
  // is shown for every version of the game that is installed. Usually one. None
  // if it fits no game, or fits several equally well.
  std::vector<std::string> SetsFor(const std::string &title, const std::map<std::string, Game> &games, const std::set<std::string> &installed);

  // For artwork that is made for these machines only, where short names are
  // clear: "VF3TB", "Daytona 2 PE". How well a picture with this name suits a
  // game: 0 not at all, 1 a near relative, 2 its parent, 3 the same game in
  // another version, 4 this very version, 5 and 6 the same by the name of the
  // ROM set.
  int Suits(const std::string &name, const Game &game, const std::map<std::string, Game> &games);

  // Goes through the folder. A picture that was there under the new name is
  // moved to a folder "Replaced" in it.
  Result Rename(const std::string &folder, const std::map<std::string, Game> &games, const std::set<std::string> &installed);
}

#endif  // INCLUDED_COVERNAMES_H
