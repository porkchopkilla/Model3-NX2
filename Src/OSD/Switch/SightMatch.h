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
 * SightMatch.h
 *
 * Model3NX2 (December 2026): some gun games draw a sight of their own. Is it
 * not where the player aims, the gun is held still at two points, and the
 * player lays our circle on the game's sight each time (GameButtons::Match).
 *
 * With two players both do it, at the same time: their guns are held at
 * different places, and each has a circle and a match of his own. It goes on
 * when both have shot. With one player nobody waits for a second one.
 */

#ifndef INCLUDED_SIGHTMATCH_H
#define INCLUDED_SIGHTMATCH_H

#ifdef __SWITCH2__

#include <string>
#include <utility>
#include <vector>

struct Game;

namespace SightMatch
{
  struct Step
  {
    std::string message;
    int seconds = 1;
    bool done = false;
    std::vector<std::pair<std::string, std::string>> settings;    // new lines for Supermodel.ini
  };

  void Begin(const Game &game);
  void Stop();                  // lets go of the guns
  bool Active();
  // Every frame, after SwitchPads::Update() and before GameButtons::Apply()
  Step Frame();
  // The players whose circle is to be seen, a bit each
  unsigned Circles();
}

#endif // __SWITCH2__
#endif // INCLUDED_SIGHTMATCH_H
