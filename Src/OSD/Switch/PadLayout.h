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
 * PadLayout.h
 *
 * Model3NX2 (December 2026): the button setup of the shooting and driving
 * games: what each game type needs, how a controller can be held, the presets
 * and the names used in Supermodel.ini. No console headers, so it can be
 * tested on a PC.
 */

#ifndef INCLUDED_PADLAYOUT_H
#define INCLUDED_PADLAYOUT_H

#include <cctype>
#include <cstdint>
#include <string>

namespace PadLayout
{
  // The kinds of games, by their controls
  enum Group { Shooting, Driving, Fighting, Soccer, Spikeout, TwinSticks, Fishing, Ski, Truck, GroupCount };

  inline const char *GroupName(int group)
  {
    static const char *const names[] = { "Shooting games", "Driving games", "Fighting games", "Virtua Striker 2",
                                         "Spikeout", "Virtual-On", "Bass Fishing", "Skiing and skating", "Magical Truck Adventure" };
    return names[group];
  }

  // Two can play with one Joy-Con each: a pair may be shared
  inline bool ForTwo(Group group) { return group == Shooting || group == Fighting || group == Soccer || group == Truck; }

  // A pair of Joy-Cons, a Pro Controller or the console itself are all Pair
  enum Hold { Pair, LeftAlone, RightAlone, HoldCount };

  // The bits of libnx's HidNpadButton
  constexpr uint64_t Bit(int n) { return uint64_t(1) << n; }
  constexpr uint64_t A = Bit(0), B = Bit(1), X = Bit(2), Y = Bit(3), StickL = Bit(4), StickR = Bit(5),
    L = Bit(6), R = Bit(7), ZL = Bit(8), ZR = Bit(9), Plus = Bit(10), Minus = Bit(11),
    Left = Bit(12), Up = Bit(13), Right = Bit(14), Down = Bit(15),
    LStickLeft = Bit(16), LStickUp = Bit(17), LStickRight = Bit(18), LStickDown = Bit(19),
    RStickLeft = Bit(20), RStickUp = Bit(21), RStickRight = Bit(22), RStickDown = Bit(23),
    LeftSL = Bit(24), LeftSR = Bit(25), RightSL = Bit(26), RightSR = Bit(27);

  constexpr uint64_t kLeftHalf = L | ZL | Minus | Left | Up | Right | Down | StickL |
    LStickLeft | LStickUp | LStickRight | LStickDown | LeftSL | LeftSR;
  constexpr uint64_t kRightHalf = R | ZR | Plus | A | B | X | Y | StickR |
    RStickLeft | RStickUp | RStickRight | RStickDown | RightSL | RightSR;

  constexpr uint64_t Buttons(Hold hold)
  {
    return hold == LeftAlone ? kLeftHalf : hold == RightAlone ? kRightHalf : kLeftHalf | kRightHalf;
  }

  // name: in the ini file. label: on the screen.
  struct ButtonName { uint64_t bit; const char *name; const char *label; };

  inline const ButtonName *ButtonNames(int &count)
  {
    static const ButtonName names[] = {
      { A, "A", "A" }, { B, "B", "B" }, { X, "X", "X" }, { Y, "Y", "Y" },
      { L, "L", "L" }, { R, "R", "R" }, { ZL, "ZL", "ZL" }, { ZR, "ZR", "ZR" },
      { Plus, "PLUS", "(+)" }, { Minus, "MINUS", "(-)" },
      { Up, "UP", "Up" }, { Down, "DOWN", "Down" }, { Left, "LEFT", "Left" }, { Right, "RIGHT", "Right" },
      { StickL, "LSTICK", "L stick click" }, { StickR, "RSTICK", "R stick click" },
      { LeftSL, "LEFT_SL", "SL (left)" }, { LeftSR, "LEFT_SR", "SR (left)" },
      { RightSL, "RIGHT_SL", "SL (right)" }, { RightSR, "RIGHT_SR", "SR (right)" },
      { LStickUp, "LSTICK_UP", "L stick up" }, { LStickDown, "LSTICK_DOWN", "L stick down" },
      { LStickLeft, "LSTICK_LEFT", "L stick left" }, { LStickRight, "LSTICK_RIGHT", "L stick right" },
      { RStickUp, "RSTICK_UP", "R stick up" }, { RStickDown, "RSTICK_DOWN", "R stick down" },
      { RStickLeft, "RSTICK_LEFT", "R stick left" }, { RStickRight, "RSTICK_RIGHT", "R stick right" },
    };
    count = int(sizeof(names) / sizeof(names[0]));
    return names;
  }

  enum Action
  {
    // Shooting
    Shoot, Second, Third, Fourth, Center,
    // Driving
    Accelerate, Brake, GearUp, GearDown, View1, View2, View3, View4, ChangeView,
    HandBrake, RearBrake, Music, RidePunch, RideKick, MachineGun, Cannon, BarrelUp, BarrelDown, SteerLeft, SteerRight,
    // The others
    Punch, Kick, Guard, Escape,
    ShortPass, LongPass, SoccerShoot,
    Shift, Beat, Charge, Jump,
    ShotLeft, ShotRight, TurboLeft, TurboRight, TurnLeft, TurnRight, TwinJump, TwinCrouch,
    Cast, Select, Reel,
    PoleLeft, PoleRight, Select1, Select2, Select3,
    Pedal,
    // All
    Start, Coin, PauseMenu, Service, Test,
    ActionCount
  };

  struct ActionInfo { const char *name; const char *label; Group group; };   // GroupCount: in all of them

  inline const ActionInfo &Info(int action)
  {
    static const ActionInfo info[ActionCount] = {
      { "Shoot",      "Shoot",                    Shooting },
      { "Second",     "Reload / 2nd trigger",     Shooting },
      { "Third",      "Trigger 2 / change view",  Shooting },
      { "Fourth",     "Star Wars: action 2",      Shooting },
      { "Center",     "Center the aim",           Shooting },
      { "Accelerate", "Accelerate",               Driving },
      { "Brake",      "Brake",                    Driving },
      { "GearUp",     "Gear up",                  Driving },
      { "GearDown",   "Gear down",                Driving },
      { "View1",      "View 1 (red)",             Driving },
      { "View2",      "View 2 (blue)",            Driving },
      { "View3",      "View 3 (yellow)",          Driving },
      { "View4",      "View 4 (green)",           Driving },
      { "ChangeView", "Change view",              Driving },
      { "HandBrake",  "Handbrake",                Driving },
      { "RearBrake",  "Rear brake (Harley)",      Driving },
      { "Music",      "Music (Harley)",           Driving },
      { "Punch",      "Punch (Motor Raid)",       Driving },
      { "Kick",       "Kick (Motor Raid)",        Driving },
      { "MachineGun", "Machine gun (Desert)", Driving },
      { "Cannon",     "Cannon (Desert)",     Driving },
      { "BarrelUp",   "Barrel up (Desert)",  Driving },
      { "BarrelDown", "Barrel down (Desert)", Driving },
      { "SteerLeft",  "Steer left",               Driving },
      { "SteerRight", "Steer right",              Driving },
      { "Punch",      "Punch",                    Fighting },
      { "Kick",       "Kick",                     Fighting },
      { "Guard",      "Guard",                    Fighting },
      { "Escape",     "Escape",                   Fighting },
      { "ShortPass",  "Short pass",               Soccer },
      { "LongPass",   "Long pass",                Soccer },
      { "Shoot",      "Shoot",                    Soccer },
      { "Shift",      "Shift",                    Spikeout },
      { "Beat",       "Beat",                     Spikeout },
      { "Charge",     "Charge",                   Spikeout },
      { "Jump",       "Jump",                     Spikeout },
      { "ShotLeft",   "Left weapon",              TwinSticks },
      { "ShotRight",  "Right weapon",             TwinSticks },
      { "TurboLeft",  "Left turbo",               TwinSticks },
      { "TurboRight", "Right turbo",              TwinSticks },
      { "TurnLeft",   "Turn left",                TwinSticks },
      { "TurnRight",  "Turn right",               TwinSticks },
      { "Jump",       "Jump",                     TwinSticks },
      { "Crouch",     "Crouch",                   TwinSticks },
      { "Cast",       "Cast",                     Fishing },
      { "Select",     "Select",                   Fishing },
      { "Reel",       "Reel in",                  Fishing },
      { "PoleLeft",   "Left pole",                Ski },
      { "PoleRight",  "Right pole",               Ski },
      { "Select1",    "Select 1",                 Ski },
      { "Select2",    "Select 2",                 Ski },
      { "Select3",    "Select 3",                 Ski },
      { "Pedal",      "Pedal",                    Truck },
      { "Start",      "Start",                    GroupCount },
      { "Coin",       "Insert coin",              GroupCount },
      { "PauseMenu",  "Pause menu",               GroupCount },
      { "Service",    "Service button",           GroupCount },
      { "Test",       "Test menu",                GroupCount },
    };
    return info[action];
  }

  inline bool Used(Group group, int action)
  {
    return group < GroupCount && (Info(action).group == group || Info(action).group == GroupCount);
  }

  // Whether two actions of the driving games can be on the same button, because
  // no game has both
  inline bool MayShare(Group group, int a, int b)
  {
    if (group != Driving || a == b)
      return false;
    const auto some = [](int x) { return x >= View1 && x <= Music; };
    const auto motorRaid = [](int x) { return x == RidePunch || x == RideKick; };
    const auto desertTank = [](int x) { return x >= MachineGun && x <= BarrelDown; };
    if (some(a) && some(b))
      return true;
    if (motorRaid(b) || (desertTank(b) && !motorRaid(a)))
    {
      const int c = a;
      a = b;
      b = c;
    }
    if (motorRaid(a))
      return some(b) || desertTank(b) || b == GearUp || b == GearDown;
    if (desertTank(a))
      return b == Brake || b == GearDown || (b >= View4 && b <= Music);
    return false;
  }

  // One Joy-Con alone is pointed like a gun in shooting games. In all the others
  // it is held sideways, rail up. Its four buttons are then, seen by the player:
  //   on the right X or Down, below A or Left, on the left B or Up, above Y or Right
  struct Buttons3 { uint64_t pair, left, right; };

  inline uint64_t Preset(Group group, Hold hold, int action)
  {
    constexpr uint64_t rightL = Down, belowL = Left, leftL = Up, aboveL = Right;
    constexpr uint64_t rightR = X, belowR = A, leftR = B, aboveR = Y;
    Buttons3 b = { 0, 0, 0 };
    switch (action)
    {
    case Shoot:      b = { ZR | A, ZL | Right,   ZR | A }; break;
    case Second:     b = { ZL | B, L | Down,     R | B }; break;
    case Third:      b = { X,      LeftSL,       RightSL }; break;
    case Fourth:     b = { Y,      LeftSR,       RightSR }; break;
    case Center:     b = { L | R,  StickL,       StickR }; break;

    case Accelerate: b = { ZR | A, rightL,       rightR }; break;
    case Brake:      b = { ZL | B, belowL,       belowR }; break;
    case GearUp:     b = { R,      LeftSR | ZL,  RightSR | ZR }; break;
    case GearDown:   b = { L,      LeftSL | L,   RightSL | R }; break;
    case View1:      b = { X,      aboveL,       aboveR }; break;
    case View2:      b = { Y,      leftL,        leftR }; break;
    case View3:      b = { Up,     0,            0 }; break;
    case View4:      b = { Down,   0,            0 }; break;
    case ChangeView: b = { X,      aboveL,       aboveR }; break;
    case HandBrake:  b = { Y,      leftL,        leftR }; break;
    case RearBrake:  b = { Y,      leftL,        leftR }; break;
    case Music:      b = { Up,     0,            0 }; break;
    // Each of these is in one game, which does not have what else is there: MayShare()
    case RidePunch:  b = { L | X,  aboveL,       aboveR }; break;
    case RideKick:   b = { R | Y,  leftL,        leftR }; break;
    case MachineGun: b = { ZL | B, belowL,       belowR }; break;
    case Cannon:     b = { L,      LeftSL | L,   RightSL | R }; break;
    // One Joy-Con alone: the stick, up and down
    case BarrelUp:   b = { RStickUp,   0,        0 }; break;
    case BarrelDown: b = { RStickDown, 0,        0 }; break;
    case SteerLeft:  b = { Left,   0,            0 }; break;
    case SteerRight: b = { Right,  0,            0 }; break;

    // The pair's as in the ini file before 0.5.0
    case Punch:      b = { B,      belowL,       belowR }; break;
    case Kick:       b = { A,      rightL,       rightR }; break;
    case Guard:      b = { Y,      leftL,        leftR }; break;
    case Escape:     b = { X,      aboveL,       aboveR }; break;
    case ShortPass:  b = { B,      belowL,       belowR }; break;
    case LongPass:   b = { A,      rightL,       rightR }; break;
    case SoccerShoot:    b = { Y,      leftL,        leftR }; break;
    case Shift:      b = { Y,      leftL,        leftR }; break;
    case Beat:       b = { B,      belowL,       belowR }; break;
    case Charge:     b = { A,      rightL,       rightR }; break;
    case Jump:       b = { X,      aboveL,       aboveR }; break;
    case ShotLeft:   b = { ZL,     belowL,       belowR }; break;
    case ShotRight:  b = { ZR,     rightL,       rightR }; break;
    case TurboLeft:  b = { L,      leftL,        leftR }; break;
    case TurboRight: b = { R,      leftL,        leftR }; break;
    case TurnLeft:   b = { RStickLeft,  LeftSL,  RightSL }; break;
    case TurnRight:  b = { RStickRight, LeftSR,  RightSR }; break;
    case TwinJump:   b = { A,      aboveL,       aboveR }; break;
    case TwinCrouch: b = { B,      ZL,           ZR }; break;
    case Cast:       b = { A,      rightL,       rightR }; break;
    case Select:     b = { B,      belowL,       belowR }; break;
    case Reel:       b = { ZL | ZR, LeftSR | ZL, RightSR | ZR }; break;
    case PoleLeft:   b = { ZL | A, LeftSL,       RightSL }; break;
    case PoleRight:  b = { ZR | B, LeftSR,       RightSR }; break;
    case Select1:    b = { X,      belowL,       belowR }; break;
    case Select2:    b = { Y,      rightL,       rightR }; break;
    case Select3:    b = { L,      leftL,        leftR }; break;
    case Pedal:      b = { A,      rightL | belowL, rightR | belowR }; break;

    case Start:      b = { Plus,   Minus,        Plus }; break;
    case Coin:       b = group == Shooting ? Buttons3{ Minus, Up, X } : Buttons3{ Minus, StickL, StickR }; break;
    case PauseMenu:  b = group == Shooting ? Buttons3{ 0, Left, Y } : Buttons3{ 0, 0, 0 }; break;
    case Service:    b = { StickL, 0,            0 }; break;
    case Test:       b = { StickR, 0,            0 }; break;
    }
    return hold == Pair ? b.pair : hold == LeftAlone ? b.left : b.right;
  }

  // The ini key, for example PadShootingRightShoot
  inline std::string Key(Group group, Hold hold, int action)
  {
    static const char *const groups[] = { "Shooting", "Driving", "Fighting", "Soccer", "Spikeout", "TwinSticks", "Fishing", "Ski", "Truck" };
    static const char *const holds[] = { "Pair", "Left", "Right" };
    return std::string("Pad") + groups[group] + holds[hold] + Info(action).name;
  }

  inline std::string ToText(uint64_t buttons, bool labels = false)
  {
    std::string text;
    int count;
    const ButtonName *names = ButtonNames(count);
    for (int i = 0; i < count; i++)
    {
      if (buttons & names[i].bit)
        text += (text.empty() ? "" : labels ? ", " : ",") + std::string(labels ? names[i].label : names[i].name);
    }
    return text.empty() ? (labels ? "-none-" : "NONE") : text;
  }

  // Unknown names are ignored
  inline uint64_t FromText(const std::string &text)
  {
    uint64_t buttons = 0;
    int count;
    const ButtonName *names = ButtonNames(count);
    size_t pos = 0;
    while (pos <= text.size())
    {
      size_t end = text.find(',', pos);
      if (end == std::string::npos)
        end = text.size();
      std::string word;
      for (size_t i = pos; i < end; i++)
      {
        if (!std::isspace((unsigned char)text[i]))
          word += char(std::toupper((unsigned char)text[i]));
      }
      for (int i = 0; i < count; i++)
      {
        if (word == names[i].name)
          buttons |= names[i].bit;
      }
      pos = end + 1;
    }
    return buttons;
  }

  // The single button to use when several are down: a real button before a
  // stick direction, so pressing a button with the stick moved works
  inline uint64_t FirstButton(uint64_t buttons)
  {
    int count;
    const ButtonName *names = ButtonNames(count);
    for (int i = 0; i < count; i++)
    {
      if (buttons & names[i].bit)
        return names[i].bit;
    }
    return 0;
  }

  // Turns a stick for a Joy-Con held sideways with its rail up. In and out:
  // x to the right, y up.
  inline void TurnSideways(Hold hold, float &x, float &y)
  {
    const float a = x, b = y;
    if (hold == LeftAlone)
    {
      x = -b;
      y = a;
    }
    else if (hold == RightAlone)
    {
      x = b;
      y = -a;
    }
  }
}

#endif // INCLUDED_PADLAYOUT_H
