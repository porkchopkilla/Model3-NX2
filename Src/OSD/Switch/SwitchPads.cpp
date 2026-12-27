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
 * SwitchPads.cpp
 *
 * Model3NX2 (December 2026). See SwitchPads.h.
 */

#ifdef __SWITCH2__

#include "SwitchPads.h"

#include <switch.h>
#include <cstdio>

// PadLayout.h has its own copy of the button bits
static_assert(PadLayout::A == HidNpadButton_A && PadLayout::Y == HidNpadButton_Y &&
              PadLayout::StickL == HidNpadButton_StickL && PadLayout::StickR == HidNpadButton_StickR &&
              PadLayout::L == HidNpadButton_L && PadLayout::ZR == HidNpadButton_ZR &&
              PadLayout::Plus == HidNpadButton_Plus && PadLayout::Minus == HidNpadButton_Minus &&
              PadLayout::Left == HidNpadButton_Left && PadLayout::Up == HidNpadButton_Up &&
              PadLayout::Right == HidNpadButton_Right && PadLayout::Down == HidNpadButton_Down &&
              PadLayout::LStickLeft == HidNpadButton_StickLLeft && PadLayout::LStickDown == HidNpadButton_StickLDown &&
              PadLayout::RStickLeft == HidNpadButton_StickRLeft && PadLayout::RStickDown == HidNpadButton_StickRDown &&
              PadLayout::LeftSL == HidNpadButton_LeftSL && PadLayout::RightSR == HidNpadButton_RightSR,
              "PadLayout.h does not match HidNpadButton");

namespace SwitchPads
{
  namespace
  {

    PadState s_pads[kPlayers];
    View s_views[kPlayers];
    Setup s_setup;
    bool s_ready = false;
    bool s_split = false;
    int s_comboUpdates = 0;
    bool s_combo = false;

    void Fill(int player, const PadState &pad, PadLayout::Hold hold, bool shared)
    {
      View &v = s_views[player];
      const bool same = v.connected && v.hold == hold && v.shared == shared;
      const uint64_t before = v.held;
      v.connected = padIsConnected(&pad);
      v.hold = hold;
      v.shared = shared;
      v.held = v.connected ? padGetButtons(&pad) & PadLayout::Buttons(hold) : 0;
      // A button that was down when the controller changed was not pressed now
      v.down = same ? v.held & ~before : 0;
      const HidAnalogStickState stick = padGetStickPos(&pad, hold == PadLayout::RightAlone ? 1 : 0);
      v.stickX = v.connected ? float(stick.x) / float(JOYSTICK_MAX) : 0.0f;
      v.stickY = v.connected ? float(stick.y) / float(JOYSTICK_MAX) : 0.0f;
      const bool both = v.connected && hold == PadLayout::Pair;
      const HidAnalogStickState right = padGetStickPos(&pad, 1);
      v.rightX = both ? float(right.x) / float(JOYSTICK_MAX) : 0.0f;
      v.rightY = both ? float(right.y) / float(JOYSTICK_MAX) : 0.0f;
    }

    PadLayout::Hold HoldOf(const PadState &pad)
    {
      const u32 style = padGetStyleSet(&pad);
      if (style & (HidNpadStyleTag_NpadFullKey | HidNpadStyleTag_NpadHandheld | HidNpadStyleTag_NpadJoyDual))
        return PadLayout::Pair;
      return style & HidNpadStyleTag_NpadJoyLeft ? PadLayout::LeftAlone :
             style & HidNpadStyleTag_NpadJoyRight ? PadLayout::RightAlone : PadLayout::Pair;
    }
  }

  void Configure(const Setup &setup)
  {
    s_setup = setup;
  }

  void Update()
  {
    if (!s_ready)
    {
      // As SDL assigns them: player 1 is also the attached Joy-Cons
      padInitialize(&s_pads[0], HidNpadIdType_No1, HidNpadIdType_Handheld);
      padInitialize(&s_pads[1], HidNpadIdType_No2);
      s_ready = true;
    }
    for (PadState &pad : s_pads)
      padUpdate(&pad);

    // Only a loose pair can be shared
    const bool split = s_setup.split && (hidGetNpadStyleSet(HidNpadIdType_No1) & HidNpadStyleTag_NpadJoyDual) &&
                       padIsConnected(&s_pads[0]) && !padIsHandheld(&s_pads[0]);
    if (split != s_split)
      fprintf(stderr, "Controllers: %s\n", split ? "the pair of Joy-Cons is split between two players" : "each player has a controller");
    s_split = split;
    if (split)
    {
      Fill(0, s_pads[0], s_setup.player1Left ? PadLayout::LeftAlone : PadLayout::RightAlone, true);
      Fill(1, s_pads[0], s_setup.player1Left ? PadLayout::RightAlone : PadLayout::LeftAlone, true);
    }
    else
    {
      for (int i = 0; i < kPlayers; i++)
        Fill(i, s_pads[i], HoldOf(s_pads[i]), false);
    }

    const bool single = !split && s_views[0].hold != PadLayout::Pair;
    const u64 both = HidNpadButton_Plus | HidNpadButton_Minus;
    const u64 combo = padGetButtons(&s_pads[0]) & both;
    s_comboUpdates = combo == both || (single && combo) ? s_comboUpdates + 1 : 0;
    s_combo = s_comboUpdates == (split ? 30 : single ? 60 : 1);
  }

  const View &Get(int player)
  {
    return s_views[player];
  }

  bool IsSplit()
  {
    return s_split;
  }

  bool MenuCombo()
  {
    return s_combo;
  }

  uint64_t AnyHeld()
  {
    uint64_t held = 0;
    for (PadState &pad : s_pads)
      held |= padGetButtons(&pad);
    return held & PadLayout::Buttons(PadLayout::Pair);
  }
}

#endif // __SWITCH2__
