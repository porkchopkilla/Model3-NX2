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
 * ControllerScreen.cpp
 *
 * Model3NX2 (December 2026). See ControllerScreen.h.
 */

#ifdef __SWITCH2__

#include "ControllerScreen.h"

#include <switch.h>
#include <SDL2/SDL.h>
#include "Game.h"
#include "RunState.h"
#include "SwitchLog.h"
#include "SwitchPads.h"

// SDL has a controller screen of its own: when a controller changes, it opens
// the system's screen from wherever it happens to be reading the buttons. After
// ours was backed out of, the controllers were still coming back, so SDL opened
// a second screen in the middle of a game's first frame. With --wrap (see
// Makefile.switch2) SDL gets this function instead. It then just reads the
// controllers as they are now.
extern "C"
{
  Result __real_hidLaShowControllerSupportForSystem(HidLaControllerSupportResultInfo *info, const HidLaControllerSupportArg *arg, bool flag);
  Result __wrap_hidLaShowControllerSupportForSystem(HidLaControllerSupportResultInfo *, const HidLaControllerSupportArg *, bool)
  {
    SwitchLog("Controllers changed (SDL wanted to show the controller screen here)");
    return MAKERESULT(Module_Libnx, LibnxError_LibAppletBadExit);     // SDL does not look at it
  }
}

namespace ControllerScreen
{
  namespace
  {
    constexpr Result kBackedOut = MAKERESULT(Module_Libnx, LibnxError_LibAppletBadExit);

    // The kinds of controllers there are, in every place, as one number
    u64 Controllers()
    {
      u64 all = 0;
      for (int i = 0; i < 8; i++)
        all = all * 257 + hidGetNpadStyleSet(HidNpadIdType(HidNpadIdType_No1 + i));
      return all * 257 + hidGetNpadStyleSet(HidNpadIdType_Handheld);
    }

    // After the screen closes the controllers take a moment to come back.
    // Waits until nothing changes any more. Returns whether there is one.
    bool Settle()
    {
      u64 now = Controllers();
      for (int i = 0, same = 0; i < 60 && same < (now ? 10 : 40); i++)
      {
        svcSleepThread(16000000);
        const u64 next = Controllers();
        same = next == now ? same + 1 : 0;
        now = next;
      }
      return now != 0;
    }

    // The system tells the program that it is in front again a moment after the
    // screen is gone. Starting to draw before that is asking for trouble. For
    // the log: how long it took. Returns false when the program is being closed.
    bool WaitUntilInFront()
    {
      const u64 begin = armGetSystemTick();
      const auto ms = [begin] { return armTicksToNs(armGetSystemTick() - begin) / 1000000; };
      do
      {
        if (!appletMainLoop())
          return false;
        svcSleepThread(16000000);
      }
      while (ms() < 3000 && (ms() < 500 || appletGetFocusState() != AppletFocusState_InFocus));
      SwitchLog("Controller screen: in front again after %llu ms (state %d)", (unsigned long long)ms(), int(appletGetFocusState()));
      return true;
    }
  }

  int PlayersOf(const Game &game)
  {
    return game.inputs & (Game::INPUT_JOYSTICK2 | Game::INPUT_GUN2 | Game::INPUT_ANALOG_GUN2 | Game::INPUT_MAGTRUCK) ? 2 : 1;
  }

  bool Show(int players, bool starting)
  {
    // What SDL asks for as well: every kind of controller, one Joy-Con held
    // sideways to register it
    padConfigureInput(8, HidNpadStyleSet_NpadStandard);
    hidSetNpadJoyHoldType(HidNpadJoyHoldType_Horizontal);

    HidLaControllerSupportArg arg;
    hidLaCreateControllerSupportArg(&arg);
    arg.hdr.player_count_min = 1;
    arg.hdr.player_count_max = players;
    // Only with this can Joy-Cons that are attached to the console be used. It
    // is for one player.
    arg.hdr.enable_single_mode = players == 1;

    bool ready = false, again = false;
    for (int turn = 1, quick = 0; !ready; turn++)
    {
      // The version for the system's own menus is always shown. The other one
      // decides for itself whether it is needed.
      HidLaControllerSupportResultInfo info = {};
      const u64 begin = armGetSystemTick();
      const Result rc = __real_hidLaShowControllerSupportForSystem(&info, &arg, false);
      const u64 ms = armTicksToNs(armGetSystemTick() - begin) / 1000000;
      const bool there = Settle();

      if (R_SUCCEEDED(rc) && there)
      {
        SwitchLog("Controller screen: %d of %d players", info.player_count, players);
        ready = true;
      }
      else if (R_FAILED(rc) && rc != kBackedOut)
      {
        SwitchLog("Controller screen: cannot be shown (0x%x)", rc);
        break;
      }
      else if (!starting && there)
      {
        SwitchLog("Controller screen: left as they were");
        ready = true;
      }
      else
      {
        // Backed out of: a game does not start like that. Show it again. A
        // screen that is gone at once was not closed by a person.
        quick = ms < 400 ? quick + 1 : 0;
        if (quick == 3)
        {
          SwitchLog("Controller screen: closes by itself (0x%x)", rc);
          break;
        }
        if (!WaitUntilInFront())        // the program is being closed
        {
          SDL_Event quit = {};
          quit.type = SDL_QUIT;
          SDL_PushEvent(&quit);
          SwitchLog("Controller screen: the program is being closed");
          break;
        }
        // The screen for two players has no place for attached Joy-Cons, so
        // someone who plays alone with them can only back out. The next one is
        // for one player and takes them.
        again = true;
        const bool alone = players == 1 || hidGetNpadStyleSet(HidNpadIdType_Handheld) != 0;
        arg.hdr.player_count_max = alone ? 1 : players;
        arg.hdr.enable_single_mode = alone;
        SwitchLog("Controller screen: backed out of%s, showing it again for %s (%d)", there ? "" : " without a controller", alone ? "one player" : "two players", turn);
        if (starting)
          RunState::Step(RunState::Stage::Starting, "showing the controller screen again");
      }
    }

    if (again)
    {
      WaitUntilInFront();
      Settle();
    }

    // The button that closed the screen is not a press for the game
    SwitchPads::Update();
    return ready;
  }
}

#endif // __SWITCH2__
