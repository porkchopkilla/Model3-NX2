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
 * GameSettings.cpp
 *
 * Model3NX2 (December 2026). See GameSettings.h.
 */

#include "GameSettings.h"
#include "GameButtons.h"
#include "Game.h"
#include "GamePresets.h"
#include "SideArt.h"
#include <algorithm>
#include <cstdio>

using namespace PadLayout;

namespace GameSettings
{
  namespace
  {
    // Percent goes in steps from low to high. The others have choices.
    enum class Kind { Check, Choice, Percent, Resolution, Rate, Split, Forget, Match, Unmatch, Calibrate };

    struct Choices { int value; const char *text; };

    struct Setting
    {
      Page page;
      const char *key;
      const char *label;
      Kind kind;
      int normal;
      unsigned effect;
      const Choices *choices;     // ends with a null text
      int low, high, step;
      const char *help;
    };

    const Choices kSamples[] = { { 1, "off" }, { 2, "2x2" }, { 3, "3x3" }, { 4, "4x4 (very heavy)" }, { 0, nullptr } };
    const Choices kFilters[] = { { 1, "sharp" }, { 0, "soft" }, { 0, nullptr } };
    const Choices kLowest[]  = { { 100, "never" }, { 75, "down to 75%" }, { 50, "down to 50%" }, { 0, nullptr } };
    const Choices kSmooth[]  = { { 0, "none (pixels)" }, { 2, "bilinear" }, { 3, "bicubic" }, { 1, "biquintic" }, { 0, nullptr } };
    const Choices kColours[] = { { 0, "off" }, { 1, "Japanese arcade" }, { 2, "studio monitor" }, { 3, "TV, Japan" }, { 4, "TV, USA" }, { 5, "TV, Europe" }, { 0, nullptr } };
    const Choices kSideArt[] = { { SideArt::Off, "off (black)" }, { SideArt::Automatic, "automatic" }, { SideArt::WholeCover, "whole cover" }, { SideArt::FilledCover, "cover, filled" }, { SideArt::Design, "arcade design" }, { 0, nullptr } };
    const Choices kWho[]     = { { 0, "none" }, { 1, "player 1" }, { 2, "player 2" }, { 3, "both" }, { 0, nullptr } };
    const Choices kVSync[]   = { { 0, "off" }, { 2, "only in the dock" }, { 1, "always" }, { 0, nullptr } };
    const Choices kBoost[]   = { { 0, "off" }, { 1, "medium" }, { 2, "high" }, { 0, nullptr } };
    const Choices kSources[] = { { 0, "stick" }, { 1, "gyro" }, { 2, "mouse" }, { 0, nullptr } };
    const Choices kRumble[]  = { { 0, "off" }, { 1, "light" }, { 2, "normal" }, { 3, "strong" }, { 0, nullptr } };
    const Choices kSides[]   = { { 0, "right one" }, { 1, "left one" }, { 0, nullptr } };

    const Choices kSeeThrough[] = { { 0, "fine dots" }, { 1, "dots, as in the arcade" }, { 2, "smooth" }, { 0, nullptr } };

    // The same ones as in the game list (Gui.cpp)
    struct Size { int x, y; bool full; };
    const Size kSizes[] = { { 854, 480, false }, { 960, 540, false }, { 1280, 720, true }, { 1600, 900, false }, { 1920, 1080, true } };
    constexpr int kSizeCount = int(sizeof(kSizes) / sizeof(kSizes[0]));

    const Setting kSettings[] = {
      { Video, "GraphicsPresets", "Best picture for this game", Kind::Check, 1, Picture | Timing, nullptr, 0, 0, 0,
        "Sets the grey lines below to suit each game. Off: your own settings." },
      { Video, "XResolution", "Resolution", Kind::Resolution, 0, Picture | Timing, nullptr, 0, 0, 0,
        "How sharp the 3D is. 1920x1080 is more than twice the work of 1280x720." },
      { Video, "WideScreen", "Widescreen", Kind::Check, 0, Picture, nullptr, 0, 0, 0,
        "Shows more of the 3D scene at the sides. More work for the graphics chip." },
      { Video, "WideBackground", "Stretch the background", Kind::Check, 0, None, nullptr, 0, 0, 0,
        "In widescreen: the 2D background gets the full width as well." },
      { Video, "Stretch", "Stretch to 16:9", Kind::Check, 0, Picture, nullptr, 0, 0, 0,
        "Fills the screen without black bars. Everything gets wider." },
      { Video, SideArt::kSetting, "Artwork beside the game", Kind::Choice, SideArt::Automatic, None, kSideArt, 0, 0, 0,
        "In place of the black bars. Automatic: your picture in Bezels, or the cover, or a design." },
      { Video, "LowestResolution", "Lower the 3D in heavy scenes", Kind::Choice, 50, Timing, kLowest, 0, 0, 0,
        "Only while the graphics chip falls behind. The best help against stutter." },
      { Video, "RenderScale", "Render scale", Kind::Percent, 100, Picture | Timing, nullptr, 25, 100, 5,
        "Draws everything smaller all the time and enlarges it." },
      { Video, "RenderScaleFilter", "Enlarging", Kind::Choice, 1, Picture, kFilters, 0, 0, 0,
        "How a picture with a render scale below 100% is enlarged." },
      { Video, "Supersampling", "Supersampling", Kind::Choice, 1, Picture | Timing, kSamples, 0, 0, 0,
        "Draws everything larger and shrinks it: smooth edges, 4 to 16 times the work." },
      { Video, "UpscaleMode", "Smoothing of 2D layers", Kind::Choice, 2, Picture, kSmooth, 0, 0, 0,
        "For text, scores and backgrounds." },
      { Video, "CRTcolors", "Colors of an old screen", Kind::Choice, 0, Picture, kColours, 0, 0, 0,
        "Changes the colors to those of a tube screen of the time." },
      { Video, "NoWhiteFlash", "No white flashes", Kind::Check, 0, Picture, nullptr, 0, 0, 0,
        "Keeps the last picture where a game turns the screen white." },
      { Video, "Transparency", "See-through surfaces", Kind::Choice, 0, Picture, kSeeThrough, 0, 0, 0,
        "This machine draws every other pixel of glass and shadows. Smooth mixes the colors." },
      { Video, "Crosshairs", "Crosshairs", Kind::Choice, 0, None, kWho, 0, 0, 0,
        "Supermodel's own crosshairs, for games that show nothing where you aim." },
      { Video, "ShowFPSOnScreen", "Show the frame rate", Kind::Check, 0, None, nullptr, 0, 0, 0,
        "In the top left corner." },

      { Speed, "HandheldScreen120Hz", "120 Hz with VRR (handheld)", Kind::Check, 1, None, nullptr, 0, 0, 0,
        "The console's screen shows a frame the moment it is ready." },
      { Speed, "ShowRefreshRate", "Show the refresh rate", Kind::Check, 0, None, nullptr, 0, 0, 0,
        "In the top left corner: 120Hz VRR or 60Hz, as the screen reports it." },
      { Speed, "DockedBoost", "Faster clocks in the dock", Kind::Choice, 0, Clocks, kBoost, 0, 0, 0,
        "Within the system's own limits. Warmer and louder. Off above 80 degrees." },
      { Speed, "VSync", "VSync", Kind::Choice, 0, None, kVSync, 0, 0, 0,
        "Waits for the screen before each frame. A 60 Hz TV can look more even with it." },
      { Speed, "Throttle", "Speed limiter", Kind::Check, 1, None, nullptr, 0, 0, 0,
        "Keeps the game at its speed. Without it, and without VSync, it runs too fast." },
      { Speed, "RefreshRate", "Game speed", Kind::Rate, 60, Timing, nullptr, 0, 0, 0,
        "The arcade machines ran at 57.5 FPS. 60 fits a TV." },

      { Controls, "Rumble", "Rumble", Kind::Choice, 2, None, kRumble, 0, 0, 0,
        "What the wheel's motor does in the arcade: contact, crashes, rough ground." },
      { Controls, "ControlPresets", "Best controls for each game", Kind::Check, 1, Aiming, nullptr, 0, 0, 0,
        "Aiming is only for gun games; the others use the stick. Off: the same for all." },
      { Controls, "AimSourceP1", "Player 1 aims with", Kind::Choice, 0, Aiming, kSources, 0, 0, 0,
        "Mouse: slide a loose Joy-Con 2 on its edge." },
      { Controls, "AimSourceP2", "Player 2 aims with", Kind::Choice, 0, Aiming, kSources, 0, 0, 0,
        "Mouse: slide a loose Joy-Con 2 on its edge." },
      { Controls, "GyroSensitivity", "Gyro sensitivity", Kind::Percent, 100, Aiming, nullptr, 25, 400, 25,
        "Try it right away: the pointer of this menu follows the gyro." },
      { Controls, "GyroSensitivityHandheld", "Gyro sensitivity, handheld", Kind::Percent, 100, Aiming, nullptr, 25, 400, 25,
        "For the console with its Joy-Cons attached. The one above is for loose controllers." },
      { Controls, "MouseSensitivity", "Mouse sensitivity", Kind::Percent, 100, Aiming, nullptr, 25, 400, 25,
        "Try it right away: the pointer of this menu follows the mouse." },
      { Controls, "GyroInvertX", "Reverse gyro left/right", Kind::Check, 0, Aiming, nullptr, 0, 0, 0, "" },
      { Controls, "GyroInvertY", "Reverse gyro up/down", Kind::Check, 0, Aiming, nullptr, 0, 0, 0, "" },
      { Controls, "AimTarget", "Target to line up the aim", Kind::Check, 1, None, nullptr, 0, 0, 0,
        "After this menu and after HOME. Each shot at it also teaches the gyro to drift less." },
      { Controls, "", "Calibrate the gyro", Kind::Calibrate, 0, Calibrate, nullptr, 0, 0, 0,
        "Once for a new controller, or when the aim drifts a lot. The target does the rest." },
      { Controls, "", "Forget the gyro calibration", Kind::Forget, 0, Aiming, nullptr, 0, 0, 0,
        "For every controller, with all it has learned." },
      { Controls, "", "Match the game's own circle", Kind::Match, 0, Match, nullptr, 0, 0, 0,
        "Do this while you are playing, not in a menu of the game. If its circle is not where you point. Two players do it together." },
      { Controls, "", "Forget the match", Kind::Unmatch, 0, Matched, nullptr, 0, 0, 0,
        "The built-in match counts again, if this game has one." },
      { Controls, "", "Joy-Cons", Kind::Split, 0, Pads, nullptr, 0, 0, 0,
        "A pair of Joy-Cons, or one for each player." },
      { Controls, "SplitPlayer1Left", "Player 1 has the", Kind::Choice, 0, Pads, kSides, 0, 0, 0,
        "When the Joy-Cons are used one by one." },
      { Controls, "SidewaysDriving", "One Joy-Con is held sideways", Kind::Check, 1, Pads, nullptr, 0, 0, 0,
        "For steering with a single Joy-Con." },
      { Controls, "AskControllers", "Ask for controllers at the start", Kind::Check, 1, None, nullptr, 0, 0, 0,
        "Shows the console's controller screen each time a game starts." },

      { Sound, "SoundVolume", "Sound volume", Kind::Percent, 100, None, nullptr, 0, 200, 10, "" },
      { Sound, "MusicVolume", "Music volume", Kind::Percent, 100, None, nullptr, 0, 200, 10,
        "The music of this game comes from a board of its own." },
      { Sound, "FlipStereo", "Swap left and right", Kind::Check, 0, None, nullptr, 0, 0, 0, "" },
    };
    constexpr int kSettingCount = int(sizeof(kSettings) / sizeof(kSettings[0]));

    std::vector<std::pair<std::string, std::string>> s_changes;

    void Note(const std::string &key, const std::string &text)
    {
      for (auto &change : s_changes)
      {
        if (change.first == key)
        {
          change.second = text;
          return;
        }
      }
      s_changes.emplace_back(key, text);
    }

    // Keeps the kind of value and its range
    template <typename T>
    void Store(Util::Config::Node &config, const std::string &key, const T &value, const std::string &text)
    {
      if (!config.TryGet(key))
        config.Set(key, value);
      else
      {
        Util::Config::Node &node = config.Get(key);
        const auto range = node.GetValue() ? node.GetValue()->GetValueRange() : nullptr;
        node.SetValue(value);
        if (range)
          node.GetValue()->SetValueRange(range);
      }
      Note(key, text);
    }

    void StoreBool(Util::Config::Node &config, const std::string &key, bool value) { Store(config, key, value, value ? "1" : "0"); }
    void StoreInt(Util::Config::Node &config, const std::string &key, int value) { Store(config, key, value, std::to_string(value)); }

    bool IsKey(const Setting &s, const char *key) { return std::string(s.key) == key; }

    // The zero points of the gyros (SwitchAim::ZeroKey)
    const char *const kZeros[] = { "GyroZeroHandheld", "GyroZeroPro", "GyroZeroLeft", "GyroZeroRight",
                                   "GyroZeroPro2", "GyroZeroLeft2", "GyroZeroRight2" };

    bool AnyZero(const Util::Config::Node &config)
    {
      return std::any_of(std::begin(kZeros), std::end(kZeros),
                         [&](const char *key) { return config[key].ValueAsDefault<std::string>("none") != "none"; });
    }

    const char *SplitKey(const Context &context)
    {
      return context.group == Driving ? "SplitJoyConsDriving" : context.group == Shooting ? "SplitJoyConsShooting" : "SplitJoyConsOthers";
    }

    bool Bool(const Util::Config::Node &config, const Setting &s)
    {
      return config[s.key].ValueAsDefault<bool>(s.normal != 0);
    }

    int Number(const Util::Config::Node &config, const Setting &s)
    {
      if (IsKey(s, "VSync"))        // was on or off once
      {
        const std::string value = config[s.key].ValueAsDefault<std::string>("0");
        return value == "2" ? 2 : value == "1" || value == "true" ? 1 : 0;
      }
      if (IsKey(s, "SplitPlayer1Left"))
        return config[s.key].ValueAsDefault<bool>(false);
      return config[s.key].ValueAsDefault<int>(s.normal);
    }

    int CurrentChoice(const Setting &s, int value, int &count)
    {
      int current = 0;
      for (count = 0; s.choices[count].text; count++)
      {
        if (s.choices[count].value == value)
          current = count;
      }
      return current;
    }

    // Lines that have no meaning for this game are left out
    bool Shown(const Setting &s, const Util::Config::Node &config, const Context &c)
    {
      const bool split = config[SplitKey(c)].ValueAsDefault<bool>(false);
      const bool model2 = c.game && c.game->platform == Game::PLATFORM_MODEL2;
      if (IsKey(s, "Transparency"))
        return model2;
      if (IsKey(s, "LowestResolution") || IsKey(s, "NoWhiteFlash"))   // the latter from the next start on, for Model 2
        return !model2;
      if (IsKey(s, "Crosshairs") || IsKey(s, "AimSourceP2"))
        return c.gunGame;
      if (IsKey(s, "AimSourceP1"))
        return c.aimed || !GamePresets::Controls(config);     // without a gun it is the pointer of the menu
      if (s.kind == Kind::Match)
        return c.match[0] != nullptr;
      if (s.kind == Kind::Unmatch)
        return (c.match[0] && config[c.match[0]].ValueAsDefault<std::string>("none") != "none") ||
               (c.match[1] && config[c.match[1]].ValueAsDefault<std::string>("none") != "none");
      if (IsKey(s, "AimTarget"))
        return c.aimed;
      if (IsKey(s, "GyroSensitivity") || IsKey(s, "GyroSensitivityHandheld") ||
          IsKey(s, "MouseSensitivity") || s.kind == Kind::Forget || s.kind == Kind::Calibrate ||
          IsKey(s, "GyroInvertX") || IsKey(s, "GyroInvertY"))
        return c.aimed;
      if (s.kind == Kind::Split)
        return c.group == Driving || c.gunGame || (c.group != Shooting && c.group != GroupCount && ForTwo(c.group));
      if (IsKey(s, "SplitPlayer1Left"))
        return (c.group == Driving || c.gunGame || (c.group != Shooting && c.group != GroupCount && ForTwo(c.group))) && split;
      if (IsKey(s, "SidewaysDriving"))
        return c.group == Driving;
      if (IsKey(s, "Rumble"))
        return c.wheel;
      if (IsKey(s, "MusicVolume"))
        return c.music;
      return true;
    }

    bool Enabled(const Setting &s, const Util::Config::Node &config)
    {
      const bool newEngine = config["New3DEngine"].ValueAsDefault<bool>(true);
      const bool super = config["Supersampling"].ValueAsDefault<int>(1) > 1;
      if (((s.effect & Picture) || IsKey(s, "LowestResolution")) && !newEngine)
        return false;                       // the old engine cannot start again in a game
      if (GamePresets::Owns(s.key))
      {
        if (GamePresets::Graphics(config))
          return false;
      }
      if (s.kind == Kind::Forget)
        return AnyZero(config);
      if (s.kind == Kind::Calibrate)
        return config[GamePresets::AimKey(config, 0)].ValueAsDefault<int>(0) == 1 || config[GamePresets::AimKey(config, 1)].ValueAsDefault<int>(0) == 1;
      if (IsKey(s, "RenderScale"))
        return !super;
      if (IsKey(s, "RenderScaleFilter"))
        return !super && config["RenderScale"].ValueAsDefault<int>(100) < 100;
      if (IsKey(s, SideArt::kSetting))
        return SideArt::HasRoom(config);    // else there are no bars
      if (IsKey(s, "WideBackground"))
        return config["WideScreen"].ValueAsDefault<bool>(false);
      return true;
    }

    std::string Value(const Setting &s, const Util::Config::Node &config, const Context &context)
    {
      switch (s.kind)
      {
      case Kind::Check:
        return Bool(config, s) ? "on" : "off";
      case Kind::Choice:
      {
        int count;
        return s.choices[CurrentChoice(s, Number(config, s), count)].text;
      }
      case Kind::Percent:
        return std::to_string(Number(config, s)) + "%";
      case Kind::Resolution:
        return std::to_string(config["XResolution"].ValueAsDefault<int>(1280)) + "x" + std::to_string(config["YResolution"].ValueAsDefault<int>(720));
      case Kind::Rate:
        return config[s.key].ValueAsDefault<float>(60.0f) < 59.0f ? "57.5 FPS (arcade)" : "60 FPS";
      case Kind::Split:
        return !config[SplitKey(context)].ValueAsDefault<bool>(false) ? "pair" : context.group == Driving ? "only one" : "one each";
      case Kind::Forget:
      case Kind::Calibrate:
      case Kind::Match:
      case Kind::Unmatch:
        return "";
      }
      return "";
    }

    // For this game, if it is known
    bool InList(const Context &c, int action)
    {
      return Used(c.group, action) && (!c.game || GameButtons::InGame(*c.game, action));
    }

    std::string ButtonLabel(const Context &c, int action)
    {
      return c.game ? GameButtons::Label(*c.game, action) : Info(action).label;
    }

    uint64_t Load(const Util::Config::Node &config, const Context &c, int action)
    {
      return FromText(config[Key(c.group, c.hold, action)].ValueAsDefault<std::string>(ToText(Preset(c.group, c.hold, action))));
    }

    void Save(Util::Config::Node &config, const Context &c, int action, uint64_t buttons)
    {
      const std::string text = ToText(buttons);
      Store(config, Key(c.group, c.hold, action), text, text);
    }
  }

  const char *PageName(Page page)
  {
    static const char *const names[PageCount] = { "Video", "Screen and speed", "Controls", "Buttons", "Sound" };
    return names[page];
  }

  bool HasPage(Page page, const Context &context)
  {
    return page != Buttons || context.group != GroupCount;
  }

  std::vector<Line> Lines(Page page, const Util::Config::Node &config, const Context &context)
  {
    std::vector<Line> lines;
    if (page == Buttons)
    {
      if (context.group == GroupCount)
        return lines;
      for (int a = 0; a < ActionCount; a++)
      {
        if (InList(context, a))
          lines.push_back({ a, ButtonLabel(context, a), ToText(Load(config, context, a), true), "Choose it, then press the button to use for it.", true });
      }
      lines.push_back({ kPreset, "Put all buttons back", "", "The buttons as they came.", true });
      return lines;
    }
    for (int i = 0; i < kSettingCount; i++)
    {
      const Setting &s = kSettings[i];
      if (s.page == page && Shown(s, config, context))
        lines.push_back({ i, IsKey(s, "AimSourceP1") && !context.aimed ? "Menu pointer" : s.label, Value(s, config, context), s.help, Enabled(s, config) });
    }
    return lines;
  }

  unsigned Change(Page page, int id, int step, Util::Config::Node &config, const Context &context)
  {
    if (page == Buttons)
    {
      if (id != kPreset || context.group == GroupCount)
        return None;
      for (int a = 0; a < ActionCount; a++)
      {
        if (Used(context.group, a))
          Save(config, context, a, Preset(context.group, context.hold, a));
      }
      return Pads;
    }
    if (id < 0 || id >= kSettingCount || kSettings[id].page != page || !Enabled(kSettings[id], config))
      return None;

    const Setting &s = kSettings[id];
    step = step < 0 ? -1 : 1;
    switch (s.kind)
    {
    case Kind::Check:
    {
      const bool on = !Bool(config, s);
      StoreBool(config, s.key, on);
      if (IsKey(s, "GraphicsPresets") || IsKey(s, "ControlPresets"))
      {
        GamePresets::Turned(config, s.key, on);
        if (IsKey(s, "ControlPresets") && !on)
        {
          // To Supermodel.ini as well
          for (const char *key : { "AimSourceP1", "AimSourceP2" })
            StoreInt(config, key, config[key].ValueAsDefault<int>(1));
        }
      }
      else if (IsKey(s, "WideScreen") && GamePresets::Graphics(config))
        GamePresets::Again(config);         // it decides the resolution, too
      break;
    }
    case Kind::Choice:
    {
      int count;
      const int current = CurrentChoice(s, Number(config, s), count);
      const int value = s.choices[(current + step + count) % count].value;
      if (IsKey(s, "SplitPlayer1Left"))
        StoreBool(config, s.key, value != 0);
      else if (IsKey(s, "AimSourceP1") || IsKey(s, "AimSourceP2"))
      {
        // For gun games only, if the controls are set for each game
        StoreInt(config, GamePresets::AimKey(config, IsKey(s, "AimSourceP2")), value);
        config.Get(s.key).SetValue(value);
      }
      else
        StoreInt(config, s.key, value);
      break;
    }
    case Kind::Percent:
    {
      // From a value in between to the next step; stops at the ends
      const int value = Number(config, s);
      const int next = step > 0 ? (value / s.step + 1) * s.step : ((value + s.step - 1) / s.step - 1) * s.step;
      const int clamped = std::clamp(next, s.low, s.high);
      if (clamped == value)
        return None;
      StoreInt(config, s.key, clamped);
      break;
    }
    case Kind::Resolution:
    {
      const int y = config["YResolution"].ValueAsDefault<int>(720);
      int next = step > 0 ? 0 : kSizeCount - 1;
      while (next >= 0 && next < kSizeCount && (step > 0 ? kSizes[next].y <= y : kSizes[next].y >= y))
        next += step;
      if (next < 0 || next >= kSizeCount)
        return None;
      StoreInt(config, "XResolution", kSizes[next].x);
      StoreInt(config, "YResolution", kSizes[next].y);
      StoreBool(config, "FullScreen", kSizes[next].full);
      break;
    }
    case Kind::Rate:
    {
      const bool arcade = config[s.key].ValueAsDefault<float>(60.0f) < 59.0f;
      Store(config, s.key, arcade ? 60.0f : 57.524f, arcade ? "60" : "57.524");
      break;
    }
    case Kind::Split:
    {
      const char *key = SplitKey(context);
      StoreBool(config, key, !config[key].ValueAsDefault<bool>(false));
      break;
    }
    case Kind::Forget:
      for (const char *key : kZeros)
        SetText(key, "none", config);
      break;
    case Kind::Match:
    case Kind::Calibrate:
      break;                              // the menu does it, or the program in the game
    case Kind::Unmatch:
      for (const char *key : context.match)
      {
        if (key)
          SetText(key, "none", config);
      }
      break;
    }
    return s.effect;
  }

  unsigned SetButton(int action, uint64_t button, Util::Config::Node &config, const Context &context, std::string &note)
  {
    note.clear();
    if (context.group == GroupCount || action < 0 || action >= ActionCount || !button)
      return None;
    Save(config, context, action, button);
    for (int a = 0; a < ActionCount; a++)
    {
      if (a == action || !Used(context.group, a) || MayShare(context.group, a, action))
        continue;
      const uint64_t other = Load(config, context, a);
      if (other & button)
      {
        Save(config, context, a, other & ~button);
        if (InList(context, a))
          note += (note.empty() ? "" : "\n") + ToText(button, true) + " no longer does: " + ButtonLabel(context, a);
      }
    }
    return Pads;
  }

  void SetText(const std::string &key, const std::string &value, Util::Config::Node &config)
  {
    Store(config, key, value, value);
  }

  std::vector<std::pair<std::string, std::string>> TakeChanges()
  {
    std::vector<std::pair<std::string, std::string>> changes;
    changes.swap(s_changes);
    return changes;
  }
}
