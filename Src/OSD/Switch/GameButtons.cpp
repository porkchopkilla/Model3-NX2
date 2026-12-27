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
 * GameButtons.cpp
 *
 * Model3NX2 (December 2026). See GameButtons.h; the presets are in
 * PadLayout.h.
 */

#ifdef __SWITCH2__

#include "GameButtons.h"
#include "SwitchAim.h"

#include "Game.h"
#include "Inputs/Inputs.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

using namespace PadLayout;

namespace GameButtons
{
  namespace
  {
    uint64_t s_buttons[HoldCount][ActionCount];
    Group s_group = GroupCount;
    bool s_sideways = true;       // one Joy-Con alone is held sideways in driving games
    int s_gear = 1;

    // 0 to 255, 128 in the middle
    UINT16 AxisValue(float v)
    {
      const float value = 128.0f + (v < 0.0f ? 128.0f : 127.0f) * std::clamp(v, -1.0f, 1.0f);
      return UINT16(std::lround(value));
    }

    Match s_match;
    bool s_holdGun = false;
    float s_holdX = 0.5f, s_holdY = 0.5f;
    struct Point { bool known; float x, y; };
    Point s_point[2] = {};

    void ApplyShooting(const Game &game, CInputs *in)
    {
      static const uint32_t analogGun[2] = { Game::INPUT_ANALOG_GUN1, Game::INPUT_ANALOG_GUN2 };
      static const uint32_t gun[2] = { Game::INPUT_GUN1, Game::INPUT_GUN2 };
      for (int p = 0; p < 2; p++)
      {
        const SwitchPads::View &view = SwitchPads::Get(p);
        UpdateCenter(p);

        // A Joy-Con on its edge has two buttons under the fingers. The one
        // that centers the gyro is no use there, so it fires as well.
        bool shoot = Held(p, Shoot);
        if (SwitchAim::MouseInUse(p))
        {
          const uint64_t shoulders = L | R | ZL | ZR;
          shoot |= (view.held & s_buttons[view.hold][Center] & shoulders) != 0;
          // Should the system keep these buttons for the mouse, they still fire
          shoot |= SwitchAim::MouseButton(p) && !(view.held & shoulders);
        }
        const bool second = Held(p, Second);

        // The pair keeps the stick mapping of the ini file. One Joy-Con has
        // only its own stick.
        float x, y;
        bool aim = SwitchAim::Get(p, x, y);
        if (!aim && view.connected && view.hold != Pair)
        {
          SwitchAim::StickPosition(p, x, y);
          aim = true;
        }

        if (game.inputs & analogGun[p])
        {
          if (s_holdGun && !aim)
          {
            SwitchAim::StickPosition(p, x, y);
            aim = true;
          }
          s_point[p] = { aim, aim ? x : 0.5f, aim ? y : 0.5f };
          if (s_holdGun)
          {
            x = s_holdX;
            y = s_holdY;
            in->analogGunX[p]->value = AxisValue(x * 2.0f - 1.0f);
            in->analogGunY[p]->value = AxisValue(1.0f - y * 2.0f);
            in->analogTriggerLeft[p]->value = in->analogTriggerRight[p]->value = 0;
            continue;
          }
          if (aim && s_match.on)
          {
            x = (x - s_match.startX) / s_match.gainX;
            y = (y - s_match.startY) / s_match.gainY;
          }
          if (aim)
          {
            in->analogGunX[p]->value = AxisValue(x * 2.0f - 1.0f);
            in->analogGunY[p]->value = AxisValue(1.0f - y * 2.0f);
          }
          in->analogTriggerLeft[p]->value = shoot;
          in->analogTriggerRight[p]->value = second;
        }
        if (game.inputs & gun[p])
        {
          if (aim)
          {
            in->gunX[p]->value = UINT16(150.0f + x * 501.0f + 0.5f);
            in->gunY[p]->value = UINT16(80.0f + y * 385.0f + 0.5f);
          }
          in->trigger[p]->value = shoot;
          in->trigger[p]->offscreenValue = second;
        }
        if (p == 0 && (game.inputs & Game::INPUT_ANALOG_JOYSTICK))
        {
          if (aim)
          {
            in->analogJoyX->value = AxisValue(x * 2.0f - 1.0f);
            in->analogJoyY->value = AxisValue(y * 2.0f - 1.0f);
          }
          in->analogJoyTrigger1->value = shoot;
          in->analogJoyEvent1->value = second;
          in->analogJoyTrigger2->value = Held(p, Third);
          in->analogJoyEvent2->value = Held(p, Fourth);
        }
      }
    }

    void ApplyDriving(CInputs *in)
    {
      const SwitchPads::View &view = SwitchPads::Get(0);
      float x = view.stickX, y = view.stickY;
      if (s_sideways)
        TurnSideways(view.hold, x, y);
      // A small dead zone, so the car goes straight with the stick at rest
      constexpr float dead = 0.05f;
      x = std::fabs(x) < dead ? 0.0f : (x - std::copysign(dead, x)) / (1.0f - dead);
      const bool left = Held(0, SteerLeft), right = Held(0, SteerRight);
      if (left != right)
        x = left ? -1.0f : 1.0f;

      in->steering->value = AxisValue(x);
      in->accelerator->value = Held(0, Accelerate) ? 0xFF : 0;
      in->brake->value = Held(0, Brake) ? 0xFF : 0;
      in->gearShiftUp->value = Held(0, GearUp);
      in->gearShiftDown->value = Held(0, GearDown);
      if (Pressed(0, GearUp))
        s_gear = std::min(s_gear + 1, 4);
      else if (Pressed(0, GearDown))
        s_gear = std::max(s_gear - 1, 0);
      in->gearShift4->value = UINT16(s_gear);
      for (int i = 0; i < 4; i++)
        in->vr[i]->value = Held(0, View1 + i);
      in->viewChange->value = Held(0, ChangeView);
      in->handBrake->value = Held(0, HandBrake);
      in->rearBrake->value = Held(0, RearBrake) ? 0xFF : 0;
      in->musicSelect->value = Held(0, Music);
    }
  }

  namespace
  {
    // The left stick or the D-pad as a stick with eight directions
    struct Directions { bool left, right, up, down; float x, y; };

    Directions ReadDirections(int player)
    {
      const SwitchPads::View &view = SwitchPads::Get(player);
      Directions d = { false, false, false, false, view.stickX, view.stickY };
      TurnSideways(view.hold, d.x, d.y);
      const float length = std::sqrt(d.x * d.x + d.y * d.y);
      if (length > 0.45f)
      {
        // Each of the eight takes an eighth of the circle
        constexpr float part = 0.38268f;
        d.left = d.x < -part * length;
        d.right = d.x > part * length;
        d.down = d.y < -part * length;
        d.up = d.y > part * length;
      }
      if (view.hold == Pair && s_group != Fishing)
      {
        d.left |= (view.held & Left) != 0;
        d.right |= (view.held & Right) != 0;
        d.up |= (view.held & Up) != 0;
        d.down |= (view.held & Down) != 0;
      }
      return d;
    }

    float WithoutDeadZone(float v)
    {
      constexpr float dead = 0.08f;
      return std::fabs(v) < dead ? 0.0f : (v - std::copysign(dead, v)) / (1.0f - dead);
    }

    void ApplyOthers(CInputs *in)
    {
      for (int p = 0; p < 2; p++)
      {
        const Directions d = ReadDirections(p);
        if (s_group == Fighting || s_group == Soccer || (s_group == Spikeout && p == 0))
        {
          in->left[p]->value = d.left;
          in->right[p]->value = d.right;
          in->up[p]->value = d.up;
          in->down[p]->value = d.down;
        }
        if (s_group == Fighting)
        {
          in->punch[p]->value = Held(p, Punch);
          in->kick[p]->value = Held(p, Kick);
          in->guard[p]->value = Held(p, Guard);
          in->escape[p]->value = Held(p, Escape);
        }
        else if (s_group == Soccer)
        {
          in->shortPass[p]->value = Held(p, ShortPass);
          in->longPass[p]->value = Held(p, LongPass);
          in->shoot[p]->value = Held(p, SoccerShoot);
        }
        else if (s_group == Truck)
        {
          const SwitchPads::View &view = SwitchPads::Get(p);
          float y = WithoutDeadZone(d.y);
          if (view.hold == Pair && (view.held & (Up | Down)))
            y = view.held & Up ? 1.0f : -1.0f;
          (p ? in->magicalLever2 : in->magicalLever1)->value = AxisValue(y);
          (p ? in->magicalPedal2 : in->magicalPedal1)->value = Held(p, Pedal);
        }
      }
      const Directions d = ReadDirections(0);
      if (s_group == Spikeout)
      {
        in->shift->value = Held(0, Shift);
        in->beat->value = Held(0, Beat);
        in->charge->value = Held(0, Charge);
        in->jump->value = Held(0, Jump);
      }
      else if (s_group == TwinSticks)
      {
        // The macros: both levers at once
        in->twinJoyForward->value = d.up;
        in->twinJoyReverse->value = d.down;
        in->twinJoyStrafeLeft->value = d.left;
        in->twinJoyStrafeRight->value = d.right;
        in->twinJoyTurnLeft->value = Held(0, TurnLeft);
        in->twinJoyTurnRight->value = Held(0, TurnRight);
        in->twinJoyJump->value = Held(0, TwinJump);
        in->twinJoyCrouch->value = Held(0, TwinCrouch);
        in->twinJoyShot1->value = Held(0, ShotLeft);
        in->twinJoyShot2->value = Held(0, ShotRight);
        in->twinJoyTurbo1->value = Held(0, TurboLeft);
        in->twinJoyTurbo2->value = Held(0, TurboRight);
      }
      else if (s_group == Fishing)
      {
        const SwitchPads::View &view = SwitchPads::Get(0);
        in->fishingRodX->value = AxisValue(WithoutDeadZone(d.x));
        in->fishingRodY->value = AxisValue(-WithoutDeadZone(d.y));
        in->fishingStickX->value = AxisValue(WithoutDeadZone(view.rightX));
        in->fishingStickY->value = AxisValue(-WithoutDeadZone(view.rightY));
        in->fishingReel->value = Held(0, Reel) ? 0xFF : 0;
        in->fishingCast->value = Held(0, Cast);
        in->fishingSelect->value = Held(0, Select);
      }
      else if (s_group == Ski)
      {
        // Left and right are the other way round here
        in->skiX->value = AxisValue(-WithoutDeadZone(d.x));
        in->skiY->value = AxisValue(-WithoutDeadZone(d.y));
        in->skiPollLeft->value = Held(0, PoleLeft);
        in->skiPollRight->value = Held(0, PoleRight);
        in->skiSelect1->value = Held(0, Select1);
        in->skiSelect2->value = Held(0, Select2);
        in->skiSelect3->value = Held(0, Select3);
      }
    }
  }

  const char *SplitKey(Group group)
  {
    return group == Shooting ? "SplitJoyConsShooting" : group == Driving ? "SplitJoyConsDriving" : "SplitJoyConsOthers";
  }

  bool InGame(const Game &game, int action)
  {
    if (!Used(GroupOf(game), action))
      return false;
    const auto has = [&game](uint32_t input) { return (game.inputs & input) != 0; };
    switch (action)
    {
    case Third:
    case Fourth:     return has(Game::INPUT_ANALOG_JOYSTICK);
    case GearUp:
    case GearDown:   return has(Game::INPUT_SHIFT4 | Game::INPUT_SHIFTUPDOWN);
    case View1:
    case View2:
    case View3:
    case View4:      return has(Game::INPUT_VR4);
    case ChangeView: return has(Game::INPUT_VIEWCHANGE);
    case HandBrake:  return has(Game::INPUT_HANDBRAKE);
    case RearBrake:
    case Music:      return has(Game::INPUT_HARLEY);
    }
    return true;
  }

  Group GroupOf(const Game &game)
  {
    if (game.inputs & (Game::INPUT_GUN1 | Game::INPUT_ANALOG_GUN1 | Game::INPUT_ANALOG_JOYSTICK))
      return Shooting;
    if (game.inputs & Game::INPUT_VEHICLE)
      return Driving;
    if (game.inputs & Game::INPUT_FIGHTING)
      return Fighting;
    if (game.inputs & Game::INPUT_SOCCER)
      return Soccer;
    if (game.inputs & Game::INPUT_SPIKEOUT)
      return Spikeout;
    if (game.inputs & Game::INPUT_TWIN_JOYSTICKS)
      return TwinSticks;
    if (game.inputs & Game::INPUT_FISHING)
      return Fishing;
    if (game.inputs & Game::INPUT_SKI)
      return Ski;
    if (game.inputs & Game::INPUT_MAGTRUCK)
      return Truck;
    return GroupCount;
  }

  void AddSettings(Util::Config::Node *config)
  {
    config->Set("SplitJoyConsShooting", false, "Controller");
    config->Set("SplitJoyConsDriving", false, "Controller");
    config->Set("SplitJoyConsOthers", false, "Controller");
    config->Set("SplitPlayer1Left", false, "Controller");
    config->Set("SidewaysDriving", true, "Controller");
    for (int g = 0; g < GroupCount; g++)
    {
      for (int h = 0; h < HoldCount; h++)
      {
        for (int a = 0; a < ActionCount; a++)
        {
          if (Used(Group(g), a))
            config->Set<std::string>(Key(Group(g), Hold(h), a), ToText(Preset(Group(g), Hold(h), a)), "Controller", "", "");
        }
      }
    }
  }

  uint64_t Read(const Util::Config::Node &config, Group group, Hold hold, int action)
  {
    const uint64_t preset = Preset(group, hold, action);
    return FromText(config[Key(group, hold, action)].ValueAsDefault<std::string>(ToText(preset)));
  }

  SwitchPads::Setup ReadSetup(const Util::Config::Node &config, Group group)
  {
    SwitchPads::Setup setup;
    if (group == Driving || (group != GroupCount && ForTwo(group)))
      setup.split = config[SplitKey(group)].ValueAsDefault<bool>(false);
    setup.player1Left = config["SplitPlayer1Left"].ValueAsDefault<bool>(false);
    return setup;
  }

  void Configure(const Util::Config::Node &config, Group group)
  {
    s_group = group;
    s_gear = 1;
    s_sideways = config["SidewaysDriving"].ValueAsDefault<bool>(true);
    for (int h = 0; h < HoldCount; h++)
    {
      for (int a = 0; a < ActionCount; a++)
        s_buttons[h][a] = group != GroupCount && Used(group, a) ? Read(config, group, Hold(h), a) : 0;
    }
    SwitchPads::Configure(ReadSetup(config, group));
  }

  bool Held(int player, int action)
  {
    const SwitchPads::View &view = SwitchPads::Get(player);
    return (view.held & s_buttons[view.hold][action]) != 0;
  }

  bool Pressed(int player, int action)
  {
    const SwitchPads::View &view = SwitchPads::Get(player);
    const uint64_t buttons = s_buttons[view.hold][action];
    // Not when another button of the same action was already held
    return (view.down & buttons) && !(view.held & ~view.down & buttons);
  }

  void UpdateCenter(int player)
  {
    const SwitchPads::View &view = SwitchPads::Get(player);
    if (Pressed(player, Center) && !(view.hold == Pair && (view.held & Minus)) && !SwitchAim::MouseInUse(player))
      SwitchAim::Center(player);
  }

  void Apply(const Game &game, CInputs *in)
  {
    if (s_group == GroupCount)
      return;
    for (int p = 0; p < 2; p++)
    {
      in->start[p]->value = Held(p, Start);
      in->coin[p]->value = Held(p, Coin);
    }
    // One set of these is enough for a cabinet: either player can press them
    in->service[0]->value = Held(0, Service) || Held(1, Service);
    in->test[0]->value = Held(0, Test) || Held(1, Test);

    if (s_group == Shooting)
      ApplyShooting(game, in);
    else if (s_group == Driving)
      ApplyDriving(in);
    else
      ApplyOthers(in);

    // The ini file's combinations with - (save, load, reset...) are made for
    // a whole controller. Two players sharing a pair would press them by
    // accident.
    if (SwitchPads::Get(0).hold != Pair)
    {
      for (const auto &ui : { in->uiExit, in->uiReset, in->uiPause, in->uiSaveState, in->uiLoadState, in->uiChangeSlot, in->uiToggleFrLimit })
        ui->value = 0;
    }
  }

  bool NeedsCircle(const Game &game)
  {
    return (game.parent.empty() ? game.name : game.parent) == "lostwsga";
  }

  const char *MatchKey(const Game &game)
  {
    const std::string &name = game.parent.empty() ? game.name : game.parent;
    return name == "lamachin" ? "AimMatchLamachin" : name == "oceanhun" ? "AimMatchOceanhun" : nullptr;
  }

  Match ReadMatch(const std::string &text)
  {
    Match m;
    m.on = sscanf(text.c_str(), "%f,%f,%f,%f", &m.startX, &m.gainX, &m.startY, &m.gainY) == 4 &&
           m.gainX > 0.2f && m.gainX < 4.0f && m.gainY > 0.2f && m.gainY < 4.0f && std::fabs(m.startX) < 2.0f && std::fabs(m.startY) < 2.0f;
    return m.on ? m : Match();
  }

  std::string MatchText(const Match &m)
  {
    char text[64];
    snprintf(text, sizeof(text), "%.4f,%.4f,%.4f,%.4f", m.startX, m.gainX, m.startY, m.gainY);
    return m.on ? text : "none";
  }

  bool SolveMatch(const float (&gun)[2], const float (&at)[2][2], Match &match)
  {
    const float apart = gun[1] - gun[0];
    Match m;
    m.gainX = (at[1][0] - at[0][0]) / apart;
    m.gainY = (at[1][1] - at[0][1]) / apart;
    m.startX = at[0][0] - m.gainX * gun[0];
    m.startY = at[0][1] - m.gainY * gun[0];
    m.on = true;
    m = ReadMatch(MatchText(m));        // the same limits
    if (m.on)
      match = m;
    return m.on;
  }

  void SetMatch(const Match &match) { s_match = match; }

  void HoldGun(bool hold, float x, float y)
  {
    s_holdGun = hold;
    s_holdX = x;
    s_holdY = y;
  }

  bool AimPoint(int player, float &x, float &y)
  {
    if (!s_point[player].known)
      return false;
    x = s_point[player].x;
    y = s_point[player].y;
    return true;
  }

  bool PausePressed()
  {
    return s_group != GroupCount && (Pressed(0, PauseMenu) || Pressed(1, PauseMenu));
  }
}

#endif // __SWITCH2__
