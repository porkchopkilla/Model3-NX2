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

    bool IsModel2(const Game &game) { return game.platform == Game::PLATFORM_MODEL2; }

    // 0 to 255, 128 in the middle
    UINT16 AxisValue(float v)
    {
      const float value = 128.0f + (v < 0.0f ? 128.0f : 127.0f) * std::clamp(v, -1.0f, 1.0f);
      return UINT16(std::lround(value));
    }

    Match s_match[2];
    float WithoutDeadZone(float v)
    {
      constexpr float dead = 0.08f;
      return std::fabs(v) < dead ? 0.0f : (v - std::copysign(dead, v)) / (1.0f - dead);
    }

    // Rail Chase 2: from the left edge to the middle of a player's sight, and
    // from there to the right edge, a gun has as far to go, but these are not
    // the same size: player 1's middle is at 3/8 of the picture, player 2's at
    // 5/8. Up and down it is a little uneven, too. The places are those sm2-emu
    // gives; what was measured on the console fits them.
    // Behind Enemy Lines turns the gun by an angle, so its sight moves faster near
    // the edges, and never quite gets there. These places are sm2-emu's, too.
    struct Knee { int count; float gun[9], at[9]; };
    struct Bent { const char *game; Knee x[2], y; };
    constexpr Knee kBelAcross = { 9, { 0.0f, 0.1255f, 0.2510f, 0.3765f, 0.5020f, 0.6275f, 0.7529f, 0.8784f, 1.0f },
                                     { 0.0427f, 0.1727f, 0.2894f, 0.3983f, 0.5036f, 0.6090f, 0.7181f, 0.8352f, 0.9613f } };
    constexpr Bent kBent[] = {
      { "rchase2a", { { 3, { 0.2510f, 0.5020f, 0.7529f }, { 0.0f, 0.375f, 1.0f } }, { 3, { 0.2510f, 0.5020f, 0.7529f }, { 0.0f, 0.625f, 1.0f } } },
                    { 3, { 0.2510f, 0.5020f, 0.8353f }, { 0.0f, 0.5f, 1.0f } } },
      { "rchase2",  { { 3, { 0.0694f, 0.5139f, 0.9583f }, { 0.0f, 0.375f, 1.0f } }, { 3, { 0.0476f, 0.4830f, 0.9184f }, { 0.0f, 0.625f, 1.0f } } },
                    { 3, { 0.0629f, 0.4286f, 0.9143f }, { 0.0f, 0.5f, 1.0f } } },
      { "bel",      { kBelAcross, kBelAcross },
                    { 9, { 0.0f, 0.1216f, 0.2471f, 0.3725f, 0.4980f, 0.6235f, 0.7490f, 0.8745f, 1.0f },
                         { 0.0435f, 0.1634f, 0.2792f, 0.3899f, 0.4984f, 0.6066f, 0.7173f, 0.8329f, 0.9565f } } },
    };
    const Bent *BentOf(const Game &game)
    {
      for (const Bent &b : kBent)
      {
        if (Is(game, b.game))
          return &b;
      }
      return nullptr;
    }
    float Along(int count, const float (&from)[9], const float (&to)[9], float v)
    {
      int i = 0;
      while (i < count - 2 && v >= from[i + 1])
        i++;
      return to[i] + (v - from[i]) * (to[i + 1] - to[i]) / (from[i + 1] - from[i]);
    }

    struct HeldGun { bool on = false; float x = 0.5f, y = 0.5f; };
    HeldGun s_heldGun[2];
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
          if (s_heldGun[p].on && !aim)
          {
            SwitchAim::StickPosition(p, x, y);
            aim = true;
          }
          s_point[p] = { aim, aim ? x : 0.5f, aim ? y : 0.5f };
          if (s_heldGun[p].on)
          {
            x = s_heldGun[p].x;
            y = s_heldGun[p].y;
            in->analogGunX[p]->value = AxisValue(x * 2.0f - 1.0f);
            in->analogGunY[p]->value = AxisValue(1.0f - y * 2.0f);
            in->analogTriggerLeft[p]->value = in->analogTriggerRight[p]->value = 0;
            continue;
          }
          if (aim && s_match[p].on)
          {
            x = (x - s_match[p].startX) / s_match[p].gainX;
            y = (y - s_match[p].startY) / s_match[p].gainY;
          }
          if (const Bent *bent = aim ? BentOf(game) : nullptr)
          {
            x = Along(bent->x[p].count, bent->x[p].at, bent->x[p].gun, x);
            y = Along(bent->y.count, bent->y.at, bent->y.gun, y);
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
          // As with the real guns: a shot past the edge of the picture reloads
          const bool past = IsModel2(game) && SwitchAim::Get(p, x, y) && (x <= 0.0f || x >= 1.0f || y <= 0.0f || y >= 1.0f);
          in->trigger[p]->value = shoot;
          in->trigger[p]->offscreenValue = second || (shoot && past);
        }
        if (p == 0 && (game.inputs & Game::INPUT_ANALOG_JOYSTICK))
        {
          if (aim)
          {
            in->analogJoyX->value = AxisValue(x * 2.0f - 1.0f);
            in->analogJoyY->value = AxisValue(y * 2.0f - 1.0f);
          }
          in->analogJoyTrigger1->value = shoot;
          if (Is(game, "skytargt"))
          {
            in->analogJoyTrigger2->value = second;
            in->viewChange->value = Held(p, Third);
          }
          else
          {
            in->analogJoyEvent1->value = second;
            in->analogJoyTrigger2->value = Held(p, Third);
            in->analogJoyEvent2->value = Held(p, Fourth);
          }
        }
      }
    }

    // What only one of the Model 2 games has
    void ApplyDrivingExtras(const Game &game, CInputs *in, float steer, float up)
    {
      const SwitchPads::View &view = SwitchPads::Get(0);
      const bool pair = view.hold == Pair;
      if (game.inputs & Game::INPUT_DESERT_TANK)
      {
        in->desertTankMachineGun->value = Held(0, MachineGun);
        in->desertTankCannon->value = Held(0, Cannon);
        float barrel = WithoutDeadZone(pair ? view.rightY : up);
        const bool raise = Held(0, BarrelUp), lower = Held(0, BarrelDown);
        // The stick by its angle, unless these two are other buttons
        if (raise != lower && std::fabs(barrel) < 0.3f)
          barrel = raise ? 1.0f : -1.0f;
        in->heightLever->value = AxisValue(barrel);
      }
      if (game.inputs & Game::INPUT_FIGHTING)       // Motor Raid, Power Sled
      {
        in->punch[0]->value = Held(0, RidePunch);
        in->kick[0]->value = Held(0, RideKick);
        in->escape[0]->value = Held(0, Music);
      }
      if (game.inputs & Game::INPUT_ANALOG_JOYSTICK) // Wave Runner
      {
        // Leaning goes with the handle bar unless the right stick does it
        const float lean = pair ? WithoutDeadZone(view.rightX) : 0.0f, pitch = pair ? WithoutDeadZone(view.rightY) : 0.0f;
        in->analogJoyX->value = AxisValue(lean != 0.0f ? lean : steer);
        in->analogJoyY->value = AxisValue(-(pitch != 0.0f ? pitch : WithoutDeadZone(up)));
      }
    }

    void ApplyDriving(const Game &game, CInputs *in)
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
      if (IsModel2(game))
        ApplyDrivingExtras(game, in, x, y);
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

    // Virtual-On on Model 2 only knows the two levers
    void MoveLevers(const Directions &d, CInputs *in)
    {
      const bool left = Held(0, TurnLeft), right = Held(0, TurnRight);
      const bool forward = !left && !right && d.up, back = !left && !right && d.down;
      in->twinJoyUp1->value = right || forward;
      in->twinJoyDown1->value = left || back;
      in->twinJoyUp2->value = left || forward;
      in->twinJoyDown2->value = right || back;
      const bool jump = Held(0, TwinJump), crouch = !jump && Held(0, TwinCrouch), aside = !jump && !crouch;
      in->twinJoyLeft1->value = jump || (aside && d.left);
      in->twinJoyRight1->value = crouch || (aside && d.right);
      in->twinJoyLeft2->value = crouch || (aside && d.left);
      in->twinJoyRight2->value = jump || (aside && d.right);
    }

    // Top Skater and Sega Water Ski: a board that slides under the player
    void ApplyBoard(const Game &game, const Directions &d, CInputs *in)
    {
      in->analogJoyX->value = AxisValue(WithoutDeadZone(d.x));
      in->analogJoyY->value = AxisValue(-WithoutDeadZone(d.y));
      in->punch[0]->value = Held(0, PoleLeft);
      in->kick[0]->value = Held(0, PoleRight);
      if (Is(game, "segawski"))
      {
        in->up[0]->value = d.up || Held(0, Select1);
        in->down[0]->value = d.down || Held(0, Select3);
        in->guard[0]->value = Held(0, Select2);
      }
      else
      {
        in->left[0]->value = d.left || Held(0, Select1);
        in->right[0]->value = d.right || Held(0, Select3);
      }
    }

    void ApplyOthers(const Game &game, CInputs *in)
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
          // Dead or Alive's buttons are hold, punch, kick
          const bool doa = Is(game, "doa");
          in->punch[p]->value = Held(p, doa ? Guard : Punch);
          in->kick[p]->value = Held(p, doa ? Punch : Kick);
          in->guard[p]->value = Held(p, doa ? Kick : Guard);
          in->escape[p]->value = InGame(game, Escape) && Held(p, Escape);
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
        if (IsModel2(game))
          MoveLevers(d, in);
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
      else if (s_group == Ski && (game.inputs & Game::INPUT_ANALOG_JOYSTICK))
        ApplyBoard(game, d, in);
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
    // A mounted gun with a trigger and no more
    case Second:     return !Is(game, "gunblade") && !Is(game, "rchase2");
    case Third:      return has(Game::INPUT_ANALOG_JOYSTICK);
    case Fourth:     return has(Game::INPUT_ANALOG_JOYSTICK) && !Is(game, "skytargt");
    case Brake:      return !has(Game::INPUT_DESERT_TANK);
    case GearUp:
    case GearDown:
      if (Is(game, "motoraid"))
        return false;
      if (has(Game::INPUT_DESERT_TANK))
        return action == GearUp;        // forward and back by turns
      return has(Game::INPUT_SHIFT4 | Game::INPUT_SHIFTUPDOWN);
    case View1:
    case View2:
    case View3:
    case View4:
    {
      int buttons = 4;
      if (Is(game, "srallyc"))
        buttons = 1;
      else if (Is(game, "desert"))
        buttons = 3;
      else if (IsModel2(game) && !Is(game, "daytona"))
        buttons = 2;
      return has(Game::INPUT_VR4) && action - View1 < buttons;
    }
    case ChangeView: return has(Game::INPUT_VIEWCHANGE);
    case HandBrake:  return has(Game::INPUT_HANDBRAKE);
    case RearBrake:  return has(Game::INPUT_HARLEY);
    case Music:      return has(Game::INPUT_HARLEY) || Is(game, "powsled");
    case RidePunch:
    case RideKick:   return has(Game::INPUT_FIGHTING);
    case MachineGun:
    case Cannon:
    case BarrelUp:
    case BarrelDown: return has(Game::INPUT_DESERT_TANK);
    case SteerLeft:
    case SteerRight: return !Is(game, "powsled");
    // The fourth button of the fighting games. Not in those that have three.
    case Escape:
      for (const char *name : { "vf2", "fvipers", "lastbrnx", "doa", "schamp", "dynamcop" })
      {
        if (Is(game, name))
          return false;
      }
      return true;
    case Select2:    return !Is(game, "topskatr");
    }
    return true;
  }

  std::string Label(const Game &game, int action)
  {
    struct Own { const char *name; int action; const char *label; };
    static const Own own[] = {
      { "skytargt", Shoot, "Machine gun" }, { "skytargt", Second, "Missile" }, { "skytargt", Third, "Change view" },
      { "bel", Shoot, "Machine gun" }, { "bel", Second, "Missile" },
      { "lostwsga", Second, "Reload / 2nd trigger" },
      { "desert", GearUp, "Forward / back" }, { "desert", MachineGun, "Machine gun" }, { "desert", Cannon, "Cannon" },
      { "desert", BarrelUp, "Barrel up" }, { "desert", BarrelDown, "Barrel down" },
      { "motoraid", RidePunch, "Punch" }, { "motoraid", RideKick, "Kick" },
      { "powsled", Accelerate, "Right pedal" }, { "powsled", Brake, "Left pedal" },
      { "powsled", RidePunch, "Entry" }, { "powsled", RideKick, "Call" }, { "powsled", Music, "Cancel error" },
      { "waverunr", Accelerate, "Throttle" }, { "srallyc", View1, "Change view" },
      { "doa", Guard, "Hold" }, { "schamp", Guard, "Barrier" }, { "dynamcop", Guard, "Jump" },
      { "dynabb", Guard, "Swing" }, { "dynabb97", Guard, "Swing" },
      { "skisuprg", PoleLeft, "Zoom out" }, { "skisuprg", PoleRight, "Zoom in" },
      { "topskatr", PoleLeft, "Jump, front" }, { "topskatr", PoleRight, "Jump, tail" },
      { "topskatr", Select1, "Select left" }, { "topskatr", Select3, "Select right" },
      { "segawski", PoleLeft, "Pitch left" }, { "segawski", PoleRight, "Pitch right" },
      { "segawski", Select1, "Select up" }, { "segawski", Select2, "Set" }, { "segawski", Select3, "Select down" },
    };
    for (const Own &o : own)
    {
      if (o.action == action && Is(game, o.name))
        return o.label;
    }
    if (GroupOf(game) == Shooting)
    {
      const bool starWars = (game.inputs & Game::INPUT_ANALOG_JOYSTICK) != 0;
      switch (action)
      {
      case Shoot:  return starWars ? "Trigger" : "Shoot";
      case Second: return starWars ? "Event button" : IsModel2(game) ? "Reload" : "2nd trigger";
      case Third:  return "Trigger 2";
      case Fourth: return "Event button 2";
      }
    }
    // Games in the place of a fighting game whose buttons have no such names
    if (IsModel2(game) && action >= Punch && action <= Escape && InGame(game, Escape))
      return "Button " + std::to_string(action - Punch + 1);
    if (action == RearBrake)
      return "Rear brake";
    if (action == Music)
      return "Music";
    return Info(action).label;
  }

  bool Is(const Game &game, const char *name)
  {
    return game.name == name || game.parent == name;
  }

  Group GroupOf(const Game &game)
  {
    if (game.inputs & (Game::INPUT_GUN1 | Game::INPUT_ANALOG_GUN1))
      return Shooting;
    if (game.inputs & Game::INPUT_VEHICLE)
      return Driving;
    // To aim with, or a board to stand on (Top Skater, Sega Water Ski)
    if (game.inputs & Game::INPUT_ANALOG_JOYSTICK)
      return game.inputs & Game::INPUT_FIGHTING ? Ski : Shooting;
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

  std::string ButtonText(int player, int action)
  {
    const uint64_t buttons = s_buttons[SwitchPads::Get(player).hold][action];
    return buttons ? ToText(buttons, true) : std::string();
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
      ApplyDriving(game, in);
    else
      ApplyOthers(game, in);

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
    for (const char *name : { "lostwsga", "vcop", "vcop2", "hotd" })
    {
      if (Is(game, name))
        return true;
    }
    return false;
  }

  const char *MatchKey(const Game &game, int player)
  {
    static const struct { const char *game, *key[2]; } games[] = {
      { "lamachin", { "AimMatchLamachin", "AimMatchLamachinP2" } },
      { "oceanhun", { "AimMatchOceanhun", "AimMatchOceanhunP2" } },
      { "gunblade", { "AimMatchGunblade", "AimMatchGunbladeP2" } },
      { "rchase2a", { "AimMatchRchase2a", "AimMatchRchase2aP2" } },     // reads its guns otherwise than its parent
      { "rchase2",  { "AimMatchRchase2",  "AimMatchRchase2P2" } },
      { "bel",      { "AimMatchBel",      "AimMatchBelP2" } },
    };
    for (const auto &g : games)
    {
      if (Is(game, g.game))
        return g.key[player];
    }
    return nullptr;
  }

  // What the players found on the console, so that nobody has to do it first.
  // Player 2's sight is player 1's in a mirror: it showed when two players did
  // The Ocean Hunter together, and for Gunblade NY sm2-emu's figures say so.
  // Rail Chase 2 and Behind Enemy Lines: see kBent.
  static Match KnownMatch(const Game &game, int player)
  {
    static const struct { const char *game; Match first; } known[] = {
      { "lamachin", { true,  0.0117f, 0.9763f,  0.0032f, 0.9810f } },
      { "oceanhun", { true,  0.0695f, 0.7050f,  0.1962f, 0.6915f } },
      { "gunblade", { true, -0.0625f, 1.1650f, -0.0895f, 1.1550f } },
    };
    for (const auto &k : known)
    {
      if (!Is(game, k.game))
        continue;
      Match m = k.first;
      if (player == 1)
        m.startX = 1.0f - m.startX - m.gainX;
      return m;
    }
    return Match();
  }

  Match SavedMatch(const Game &game, int player, const Util::Config::Node &config)
  {
    const char *key = MatchKey(game, player);
    if (!key)
      return Match();
    const Match m = ReadMatch(config[key].ValueAsDefault<std::string>("none"));
    return m.on ? m : KnownMatch(game, player);
  }

  const char *MatchFrom(const Game &game, int player, const Util::Config::Node &config)
  {
    const char *key = MatchKey(game, player);
    if (key && ReadMatch(config[key].ValueAsDefault<std::string>("none")).on)
      return "own match";
    return KnownMatch(game, player).on || BentOf(game) ? "built in" : "as it comes";
  }

  void Bend(const Game &game, int player, float &x, float &y)
  {
    if (const Bent *bent = BentOf(game))
    {
      x = Along(bent->x[player].count, bent->x[player].gun, bent->x[player].at, x);
      y = Along(bent->y.count, bent->y.gun, bent->y.at, y);
    }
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

  bool SolveMatch(const float (&gun)[2][2], const float (&at)[2][2], Match &match)
  {
    Match m;
    m.gainX = (at[1][0] - at[0][0]) / (gun[1][0] - gun[0][0]);
    m.gainY = (at[1][1] - at[0][1]) / (gun[1][1] - gun[0][1]);
    m.startX = at[0][0] - m.gainX * gun[0][0];
    m.startY = at[0][1] - m.gainY * gun[0][1];
    m.on = true;
    m = ReadMatch(MatchText(m));        // the same limits
    if (m.on)
      match = m;
    return m.on;
  }

  void SetMatch(int player, const Match &match) { s_match[player] = match; }

  void HoldGun(int player, bool hold, float x, float y) { s_heldGun[player] = { hold, x, y }; }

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
