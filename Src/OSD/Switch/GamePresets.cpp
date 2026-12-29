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
 * GamePresets.cpp
 *
 * Model3NX2 (December 2026). See GamePresets.h.
 */

#ifdef __SWITCH2__

#include "GamePresets.h"
#include "GameButtons.h"
#include "Game.h"
#include <algorithm>
#include <iterator>

namespace GamePresets
{
  namespace
  {
    // How much work a game is for the graphics chip
    enum Load { Light, Medium, Heavy };

    /*
     * From logs of the console in handheld mode, at 1920x1080 (share of frames
     * with a lowered 3D resolution, and the lowest):
     *   The Lost World 5%, 75%        Virtua Fighter 3 26%, 36%
     *   Bass Fishing 55%, 58%         Scud Race 92%, 58%
     *   Dirt Devils 94%, 67%          L.A. Machineguns 89%, 36%, with stutter
     * and at 1280x720 Daytona USA 2 with 14%, 75%. The others are not measured;
     * they count as heavy on the later boards (Step 2.x) and medium otherwise.
     * Model 2 games draw a few thousand polygons, without lights or blending:
     * light, until logs say something else.
     */
    struct Known { const char *name; Load load; };
    const Known kKnown[] = {
      { "lostwsga", Light }, { "vf3", Medium }, { "bassdx", Medium }, { "scud", Medium }, { "dirtdvls", Medium },
      { "lamachin", Heavy }, { "swtrilgy", Heavy }, { "daytona2", Heavy },
    };

    Load LoadOf(const Game &game)
    {
      if (game.platform == Game::PLATFORM_MODEL2)
        return Light;
      const std::string &name = game.parent.empty() ? game.name : game.parent;
      for (const Known &k : kKnown)
      {
        if (name == k.name)
          return k.load;
      }
      return !game.stepping.empty() && game.stepping[0] == '2' ? Heavy : Medium;
    }

    const Picture kPictures[] = { { 1280, 720, true }, { 1600, 900, false }, { 1920, 1080, true } };

    struct Number { const char *key; int normal, preset; int own; };
    Number s_numbers[] = {
      { "XResolution", 1280, 0, 0 }, { "YResolution", 720, 0, 0 },
      { "Supersampling", 1, 1, 0 }, { "RenderScale", 100, 100, 0 }, { "LowestResolution", 50, 50, 0 },
    };
    bool s_fullScreen = true;           // the player's own
    bool s_gunGame = false, s_docked = false;
    Game s_game;

    const char *const kAim[2] = { "AimSourceP1", "AimSourceP2" };
    const char *const kGunAim[2] = { "GunAimP1", "GunAimP2" };

    template <typename T>
    void Put(Util::Config::Node &config, const std::string &key, const T &value)
    {
      if (!config.TryGet(key))
      {
        config.Set(key, value);
        return;
      }
      Util::Config::Node &node = config.Get(key);
      const auto range = node.GetValue() ? node.GetValue()->GetValueRange() : nullptr;
      node.SetValue(value);
      if (range)
        node.GetValue()->SetValueRange(range);
    }

    void RememberPicture(const Util::Config::Node &config)
    {
      for (Number &n : s_numbers)
        n.own = config[n.key].ValueAsDefault<int>(n.normal);
      s_fullScreen = config["FullScreen"].ValueAsDefault<bool>(true);
    }
  }

  void AddSettings(Util::Config::Node *config)
  {
    config->Set("GraphicsPresets", true, "Play");
    config->Set("ControlPresets", true, "Controller");
    config->Set("AimTarget", true, "Controller");
    config->Set("Rumble", 2, "Controller", 0, 3);
    for (const char *key : { "AimMatchLamachin", "AimMatchLamachinP2", "AimMatchOceanhun", "AimMatchOceanhunP2", "AimMatchGunblade", "AimMatchGunbladeP2",
                             "AimMatchRchase2", "AimMatchRchase2P2", "AimMatchRchase2a", "AimMatchRchase2aP2", "AimMatchBel", "AimMatchBelP2" })
      config->Set<std::string>(key, "none", "Controller", "", "");
    config->Set("GunAimP1", 1, "Controller", 0, 2);
    config->Set("GunAimP2", 1, "Controller", 0, 2);
  }

  Picture PictureFor(const Game &game, bool docked, bool wide)
  {
    // The dock gives the graphics chip almost twice the speed: one size more.
    // Widescreen draws a third more.
    int size = 2 - int(LoadOf(game)) + (docked ? 1 : 0) - (wide ? 1 : 0);
    return kPictures[std::clamp(size, 0, 2)];
  }

  bool Graphics(const Util::Config::Node &config) { return config["GraphicsPresets"].ValueAsDefault<bool>(true); }
  bool Controls(const Util::Config::Node &config) { return config["ControlPresets"].ValueAsDefault<bool>(true); }

  bool Owns(const std::string &key)
  {
    return key == "FullScreen" || std::any_of(std::begin(s_numbers), std::end(s_numbers), [&](const Number &n) { return key == n.key; });
  }

  const char *AimKey(const Util::Config::Node &config, int player)
  {
    return (Controls(config) ? kGunAim : kAim)[player != 0];
  }

  void Apply(Util::Config::Node &config, const Game &game, bool docked)
  {
    s_game = game;
    s_gunGame = GameButtons::GroupOf(game) == PadLayout::Shooting;
    s_docked = docked;
    RememberPicture(config);
    Again(config);
  }

  void SetDocked(bool docked) { s_docked = docked; }

  void Turned(Util::Config::Node &config, const std::string &key, bool on)
  {
    // Until it is turned on the player's own are in use, and may have changed
    if (key == "GraphicsPresets" && on)
      RememberPicture(config);
    else if (key == "GraphicsPresets")
    {
      for (const Number &n : s_numbers)
        Put(config, n.key, n.own);
      Put(config, "FullScreen", s_fullScreen);
    }
    else if (key == "ControlPresets" && !on)
      KeepAim(config);
    Again(config);
  }

  void KeepAim(Util::Config::Node &config)
  {
    for (int p = 0; p < 2; p++)
      Put(config, kAim[p], config[kGunAim[p]].ValueAsDefault<int>(1));
  }

  void Again(Util::Config::Node &config)
  {
    if (Graphics(config))
    {
      const Picture picture = PictureFor(s_game, s_docked, config["WideScreen"].ValueAsDefault<bool>(false));
      for (const Number &n : s_numbers)
        Put(config, n.key, n.preset ? n.preset : n.key[0] == 'X' ? picture.width : picture.height);
      Put(config, "FullScreen", picture.fullScreen);
    }
    if (Controls(config))
    {
      for (int p = 0; p < 2; p++)
        Put(config, kAim[p], s_gunGame ? config[kGunAim[p]].ValueAsDefault<int>(1) : 0);
    }
  }

  bool Circle()
  {
    return GameButtons::NeedsCircle(s_game);
  }

  std::string Describe(const Util::Config::Node &config)
  {
    static const char *const loads[] = { "light", "medium", "heavy" };
    static const char *const aims[] = { "stick", "gyro", "mouse" };
    std::string text = "Presets: picture ";
    if (Graphics(config))
      text += "for a " + std::string(loads[LoadOf(s_game)]) + " game, " + std::to_string(config["XResolution"].ValueAsDefault<int>(0)) + "x" + std::to_string(config["YResolution"].ValueAsDefault<int>(0));
    else
      text += "off";
    text += "; controls ";
    if (Controls(config))
      text += s_gunGame ? "for a gun game, " + std::string(aims[std::clamp(config[kAim[0]].ValueAsDefault<int>(0), 0, 2)]) : "for the stick";
    else
      text += "off";
    return text;
  }
}

#endif // __SWITCH2__
