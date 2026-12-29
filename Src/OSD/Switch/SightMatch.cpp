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
 * SightMatch.cpp
 *
 * Model3NX2 (December 2026). See SightMatch.h.
 */

#ifdef __SWITCH2__

#include "SightMatch.h"
#include "Game.h"
#include "GameButtons.h"
#include "PadLayout.h"
#include "SwitchPads.h"
#include "OSD/Logger.h"

namespace SightMatch
{
  namespace
  {
    constexpr int kSettles = 90;                // frames until the game's sight has arrived
    // Where the guns are held: player, point, x and y. Not at the same place,
    // so that the two sights can be told apart.
    constexpr float kGun[2][2][2] = { { { 0.3f, 0.3f }, { 0.7f, 0.7f } }, { { 0.7f, 0.3f }, { 0.3f, 0.7f } } };

    int s_point = -1;                           // -1: not active
    int s_frames = 0;
    unsigned s_players = 0;                     // who takes part
    unsigned s_waiting = 0;                     // who still has to shoot at this point
    float s_at[2][2][2] = {};
    float s_gun[2][2][2] = {};                  // kGun, as far as the game is known to bend it
    const char *s_keys[2] = {};

    void NextPoint(int point)
    {
      s_point = point;
      s_frames = 0;
      s_waiting = s_players;
    }

    std::string Text()
    {
      const std::string step = std::to_string(s_point + 1) + " of 2: ";
      if (s_frames < kSettles)
        return step + (s_players == 3 ? "wait until the game's own sights stand still.\nBoth players have to be in the game. To stop: pause menu."
                                      : "wait until the game's own circle stands still.\nTo stop: pause menu.");
      if (s_players != 3)
        return step + "put the red circle on the game's own circle and shoot.\nIt stands still meanwhile. To stop: pause menu.";
      if (s_waiting == 3)
        return step + "put your circle on your own sight in the game, then shoot.\nPlayer 1 is red, player 2 is green. To stop: pause menu.";
      if (s_waiting == 1)
        return step + "player 2 is done. Player 1: put the red circle\non your own sight in the game, then shoot.";
      std::string button = GameButtons::ButtonText(0, PadLayout::Second);
      if (const size_t comma = button.rfind(", "); comma != std::string::npos)
        button.replace(comma, 2, " or ");
      return step + "player 1 is done. Player 2: put the green circle\non your own sight in the game, then shoot." +
             (button.empty() ? std::string() : "\nNo player 2? Player 1 presses " + button + ".");
    }
  }

  void Begin(const Game &game)
  {
    s_players = 0;
    for (int p = 0; p < 2; p++)
    {
      s_keys[p] = GameButtons::MatchKey(game, p);
      const bool plays = p == 0 || ((game.inputs & Game::INPUT_ANALOG_GUN2) && SwitchPads::Get(p).connected);
      if (!s_keys[p] || !plays)
        continue;
      s_players |= 1u << p;
      GameButtons::SetMatch(p, GameButtons::Match());         // the gun as it comes
      for (int point = 0; point < 2; point++)
      {
        float (&gun)[2] = s_gun[p][point];
        gun[0] = kGun[p][point][0];
        gun[1] = kGun[p][point][1];
        GameButtons::Bend(game, p, gun[0], gun[1]);
      }
    }
    if (!s_players)
      return Stop();
    InfoLog("Matching the game's sight: for %s", s_players == 3 ? "both players" : "one player");
    NextPoint(0);
  }

  void Stop()
  {
    s_point = -1;
    s_players = s_waiting = 0;
    GameButtons::HoldGun(0, false);
    GameButtons::HoldGun(1, false);
  }

  bool Active() { return s_point >= 0; }

  unsigned Circles() { return s_frames < kSettles ? s_players : s_waiting; }

  Step Frame()
  {
    Step step;
    if (!Active())
      return step;
    s_frames++;
    for (int p = 0; p < 2; p++)
      GameButtons::HoldGun(p, true, kGun[p][s_point][0], kGun[p][s_point][1]);
    // Has the second player left?
    if ((s_players & 2) && !SwitchPads::Get(1).connected)
    {
      s_players &= ~2u;
      s_waiting &= ~2u;
    }
    if (s_frames >= kSettles)
    {
      // Nobody at the second controller: go on without
      if (s_waiting == 2 && GameButtons::Pressed(0, PadLayout::Second))
      {
        InfoLog("Matching the game's sight: without player 2");
        s_players = 1;
        s_waiting = 0;
      }
      for (int p = 0; p < 2; p++)
      {
        float x, y;
        if (!(s_waiting & (1u << p)) || !GameButtons::Pressed(p, PadLayout::Shoot) || !GameButtons::AimPoint(p, x, y))
          continue;
        s_at[p][s_point][0] = x;
        s_at[p][s_point][1] = y;
        s_waiting &= ~(1u << p);
        InfoLog("Matching the game's sight: player %d, the gun at %.2f, %.2f; the circle at %.3f, %.3f", p + 1, kGun[p][s_point][0], kGun[p][s_point][1], x, y);
      }
    }
    if (s_waiting)
    {
      step.message = Text();
      return step;
    }
    if (s_point == 0)
    {
      NextPoint(1);
      step.message = Text();
      return step;
    }

    std::string wrong;
    for (int p = 0; p < 2; p++)
    {
      if (!(s_players & (1u << p)))
        continue;
      GameButtons::Match match;
      if (GameButtons::SolveMatch(s_gun[p], s_at[p], match))
        step.settings.emplace_back(s_keys[p], GameButtons::MatchText(match));
      else
        wrong += (wrong.empty() ? "player " : " and player ") + std::to_string(p + 1);
    }
    step.done = true;
    step.seconds = 4;
    if (wrong.empty())
      step.message = s_players == 3 ? "Matched. The game's sights now go where each of you points." : "Matched. The game's circle now goes where you point.";
    else if (s_players != 3)
      step.message = "That does not fit together. Nothing has changed.";
    else
      step.message = "That does not fit together for " + wrong + ".\nNothing has changed there.";
    Stop();
    return step;
  }
}

#endif // __SWITCH2__
