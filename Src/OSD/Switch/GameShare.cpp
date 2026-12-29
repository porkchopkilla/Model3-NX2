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
 * GameShare.cpp
 *
 * Model3NX2 (December 2026). See GameShare.h.
 */

#ifdef __SWITCH2__

#include "GameShare.h"
#include "CabinetLink.h"
#include "CabinetSetup.h"
#include "ControlsScreen.h"
#include "GuestConsole.h"
#include "GuestCopy.h"
#include "Handover.h"
#include "Model2Cabinet.h"
#include "SideArt.h"
#include "SwitchPads.h"
#include "Rows.h"
#include "Themes.h"
#include "Game.h"
#include "Model2/Model2.h"
#include "OSD/Logger.h"
#include "Pkgs/imgui/imgui.h"

#include <SDL.h>
#include <SDL_egl.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <fstream>
#include <iterator>
#include <memory>
#include <vector>

namespace GameShare
{
  const char *const kSetting = "GameShareCabinets";

  namespace
  {
    enum class Phase { Off, Invited, Loading, Playing };
    Phase s_phase = Phase::Off;
    bool s_prepared = false;            // the second recompiler has its memory
    std::string s_noCopy;               // why it has not
    // Never deleted: the emulator's network board may still have it at the end
    CabinetLink *s_link = nullptr;
    bool s_paused = false;
    bool s_wasConnected = false, s_wasLinked = false, s_toldFailed = false;
    int s_frames = 0;

    // A Model 2 game's first cabinet
    CModel2 *s_model2 = nullptr;
    std::unique_ptr<Model2Cabinet> s_cabinet;
    int s_apart = 0;                    // frames for which the two could have linked up
    int s_quietUntil = 0;               // no more advice before this frame
    bool s_toldSteps = false, s_toldApart = false;

    constexpr float kScale3D = 0.5f;    // of 1280x720, for the other console

    void Log(const char *text, bool error)
    {
      if (error)
        ErrorLog("%s", text);
      else
        InfoLog("%s", text);
    }

    // From the threads of the second copy
    void CopyLog(int level, const char *text)
    {
      if (level >= 2)
        ErrorLog("[Cabinet 2] %s", text);
      else if (level == 1)
        InfoLog("[Cabinet 2] %s", text);
    }

    void CopyPicture(const uint8_t *pixels, unsigned x, unsigned width)
    {
      GuestConsole::Picture(pixels, x, width, true);
    }

    // The artwork beside the game, for the other console's screen
    GuestPlace s_place = {};
    int s_art = -1;                     // SideArt::Kind that it has got

    void SendArt(const Util::Config::Node &config)
    {
      const int kind = SideArt::Get(config);
      if (kind == s_art)
        return;
      s_art = kind;
      if (s_place.width == kGuestWidth)
        return;                         // no bars
      SidePicture::Layout layout;
      layout.width = kGuestWidth;
      layout.height = kGuestHeight;
      layout.x = int(s_place.from);
      layout.w = int(s_place.width);
      layout.y = int(s_place.y + s_place.edge);
      layout.h = int(s_place.h - s_place.edge * 2);
      GuestConsole::Around(SideArt::Whole(config, layout));
    }

    /*
     * Screens
     */
    constexpr const char *kTitle = "GameShare: two consoles, two linked cabinets";

    void Frame(ImDrawList *draw, const ImVec2 &size, float s, const std::string &below)
    {
      using Themes::Colour;
      const float unit = ImGui::GetFontSize(), wide = size.x - 48.0f * s;
      Themes::DrawBar(draw, ImVec2(0, 0), ImVec2(size.x, 96.0f * s), true);
      Themes::DrawBar(draw, ImVec2(0, size.y - 64.0f * s), size, false);
      ControlsScreen::DrawLine(draw, 0, size.x * 0.5f, 34.0f * s, wide, unit * 1.5f, Themes::Get32(Colour::Text), kTitle);
      ControlsScreen::DrawLine(draw, 0, size.x * 0.5f, 71.0f * s, wide, unit * 1.08f, Themes::Get32(Colour::Accent), below);
    }

    // A console: a screen with a Joy-Con on either side
    void DrawConsole(ImDrawList *draw, const ImVec2 &middle, float s, const char *screen, const char *under, bool ours)
    {
      using Themes::Colour;
      const float w = 178.0f * s, h = 100.0f * s, joy = 27.0f * s, line = std::max(1.6f * s, 1.0f), round = 13.0f * s;
      const ImVec2 p(middle.x - w * 0.5f, middle.y - h * 0.5f), q(middle.x + w * 0.5f, middle.y + h * 0.5f);
      const ImU32 edge = Themes::Get32(Colour::Dim), body = Themes::Get32(Colour::Solid);
      const ImVec2 l(p.x - joy, p.y), r(q.x + joy, q.y);
      draw->AddRectFilled(l, ImVec2(p.x, q.y), body, round, ImDrawFlags_RoundCornersLeft);
      draw->AddRect(l, ImVec2(p.x, q.y), edge, round, ImDrawFlags_RoundCornersLeft, line);
      draw->AddRectFilled(ImVec2(q.x, p.y), r, body, round, ImDrawFlags_RoundCornersRight);
      draw->AddRect(ImVec2(q.x, p.y), r, edge, round, ImDrawFlags_RoundCornersRight, line);
      draw->AddCircle(ImVec2(p.x - joy * 0.5f, p.y + h * 0.30f), 7.0f * s, edge, 0, line);
      draw->AddCircle(ImVec2(q.x + joy * 0.5f, p.y + h * 0.60f), 7.0f * s, edge, 0, line);
      draw->AddRectFilled(p, q, Themes::Get32(Colour::Accent, ours ? 0.30f : 0.14f));
      draw->AddRect(p, q, edge, 0.0f, 0, line);
      const float unit = ImGui::GetFontSize();
      ControlsScreen::DrawLine(draw, 0, middle.x, middle.y, w - 16.0f * s, unit * 1.05f, Themes::Get32(Colour::Text), screen);
      ControlsScreen::DrawLine(draw, 0, middle.x, q.y + 20.0f * s, w + 2.0f * joy + 60.0f * s, unit * 0.9f, Themes::Get32(Colour::Text), under);
    }

    void DrawBoth(ImDrawList *draw, const ImVec2 &size, float s, float y, float time)
    {
      using Themes::Colour;
      const float middle = size.x * 0.5f, apart = 262.0f * s;
      // The link, with something travelling along it
      const float from = middle - apart + 128.0f * s, to = middle + apart - 128.0f * s;
      draw->AddLine(ImVec2(from, y), ImVec2(to, y), Themes::Get32(Colour::Dim, 0.7f), 2.0f * s);
      for (int i = 0; i < 3; i++)
      {
        const float at = std::fmod(time * 0.5f + i / 3.0f, 1.0f);
        draw->AddCircleFilled(ImVec2(from + (to - from) * at, y), 4.0f * s, Themes::Get32(Colour::Accent));
        draw->AddCircleFilled(ImVec2(to - (to - from) * at, y), 2.5f * s, Themes::Get32(Colour::Text));
      }
      DrawConsole(draw, ImVec2(middle - apart, y), s, "Cabinet 1", "This console: you", true);
      DrawConsole(draw, ImVec2(middle + apart, y), s, "Cabinet 2", "The other console", false);
    }

    void PaintInvite(ImDrawList *draw, const ImVec2 &size, float s, const std::string &title, bool leftOne, bool wait)
    {
      using Themes::Colour;
      const float unit = ImGui::GetFontSize(), middle = size.x * 0.5f, bar = size.y - 32.0f * s;
      Frame(draw, size, s, title);
      DrawBoth(draw, size, s, 184.0f * s, float(double(SDL_GetTicks64()) / 1000.0));

      const ImVec2 p(middle - 560.0f * s, 278.0f * s), q(middle + 560.0f * s, size.y - 82.0f * s);
      Themes::DrawPanel(draw, p, q);
      static const char *const steps[][2] = {
        { "On the other console", "HOME Menu > GameShare > Join GameShare > A Local User" },
        { "On this console", "Look for the other one, with the button below" },
        { "On the other console", "Choose this console as soon as it is in the list" },
        { "On this console", "When the other player is listed, start. The game loads then." },
      };
      constexpr int count = int(sizeof(steps) / sizeof(steps[0]));
      const float step = (q.y - p.y - 58.0f * s) / count;
      for (int i = 0; i < count; i++)
      {
        const float y = p.y + 10.0f * s + step * (i + 0.5f), x = p.x + 46.0f * s, radius = 19.0f * s;
        draw->AddCircleFilled(ImVec2(x, y), radius, Themes::Get32(Colour::Accent));
        ControlsScreen::DrawLine(draw, 0, x, y, radius * 1.6f, unit * 1.05f, Themes::Get32(Colour::OnAccent), std::to_string(i + 1));
        const float left = x + 40.0f * s, room = q.x - 24.0f * s - left;
        ControlsScreen::DrawLine(draw, -1, left, y - 12.0f * s, room, unit * 0.85f, Themes::Get32(Colour::Dim), steps[i][0]);
        ControlsScreen::DrawLine(draw, -1, left, y + 13.0f * s, room, unit * 1.08f, Themes::Get32(Colour::Text), steps[i][1]);
      }
      ControlsScreen::DrawLine(draw, 0, middle, q.y - 25.0f * s, q.x - p.x - 48.0f * s, unit * 0.85f, Themes::Get32(Colour::Dim),
                               "The other console needs neither the game nor homebrew. Keep the two close to each other.");
      if (wait)
      {
        ControlsScreen::DrawLine(draw, 0, middle, bar, size.x - 56.0f * s, unit, Themes::Get32(Colour::Text), "One moment...");
        return;
      }
      float x = 28.0f * s;
      x += ControlsScreen::DrawHint(draw, x, bar, leftOne ? "Right" : "A") + 8.0f * s;
      ControlsScreen::DrawLine(draw, -1, x, bar, middle - x, unit, Themes::Get32(Colour::Text), "Look for the other console");
      const std::string alone = "Play alone";
      const float width = ControlsScreen::DrawLine(draw, 1, size.x - 28.0f * s, bar, middle - 120.0f * s, unit, Themes::Get32(Colour::Text), alone);
      const char *key = leftOne ? "Down" : "B";
      ControlsScreen::DrawHint(draw, size.x - 28.0f * s - width - 8.0f * s - Themes::KeyWidth(key), bar, key);
    }

    void PaintProblem(ImDrawList *draw, const ImVec2 &size, float s, const std::string &title, const std::string &text, bool leftOne, bool again)
    {
      using Themes::Colour;
      const float unit = ImGui::GetFontSize(), middle = size.x * 0.5f, bar = size.y - 32.0f * s;
      Frame(draw, size, s, title);
      const float width = 936.0f * s, most = size.y - 330.0f * s, margin = 32.0f * s;
      const float height = std::min(ImGui::GetFont()->CalcTextSizeA(unit * 1.1f, FLT_MAX, width, text.c_str()).y, most);
      const ImVec2 p(middle - width * 0.5f - margin, (size.y + 32.0f * s - height) * 0.5f - margin), q(middle + width * 0.5f + margin, p.y + height + 2.0f * margin);
      Themes::DrawPanel(draw, p, q);
      ControlsScreen::DrawText(draw, ImVec2(p.x + margin, p.y + margin), width, height, unit * 1.1f, Themes::Get32(Colour::Text), text);
      float x = 28.0f * s;
      x += ControlsScreen::DrawHint(draw, x, bar, leftOne ? "Right" : "A") + 8.0f * s;
      x += ControlsScreen::DrawLine(draw, -1, x, bar, 420.0f * s, unit, Themes::Get32(Colour::Text), "Play alone") + 40.0f * s;
      if (!again)
        return;
      x += ControlsScreen::DrawHint(draw, x, bar, leftOne ? "Down" : "B") + 8.0f * s;
      ControlsScreen::DrawLine(draw, -1, x, bar, 420.0f * s, unit, Themes::Get32(Colour::Text), "Try again");
    }

    // Paints until A (1) or B (0) is pressed. -1: the program is being closed.
    int Ask(SDL_Window *window, const Util::Config::Node &config, const std::function<void(ImDrawList *, const ImVec2 &, float, bool leftOne)> &paint)
    {
      SwitchPads::Update();             // what is held now was not pressed here
      int answer = -2;
      for (int released = 0;;)
      {
        SDL_Event event;
        while (SDL_PollEvent(&event))
        {
          if (event.type == SDL_QUIT)
            return -1;
        }
        SwitchPads::Update();
        bool leftOne = false;
        for (int player = 0; player < SwitchPads::kPlayers; player++)
        {
          const SwitchPads::View &view = SwitchPads::Get(player);
          if (!view.connected)
            continue;
          const bool left = view.hold == PadLayout::LeftAlone;
          if (player == 0)
            leftOne = left;
          if (view.down & (left ? PadLayout::Right : PadLayout::A))
            answer = 1;
          else if (view.down & (left ? PadLayout::Down : PadLayout::B))
            answer = 0;
        }
        // Whatever comes next must not see the button
        if (answer >= 0 && (!SwitchPads::AnyHeld() || ++released > 60))
          return answer;
        ControlsScreen::Canvas(window, config, [&](ImDrawList *draw, const ImVec2 &size, float s) { paint(draw, size, s, leftOne); });
        SDL_Delay(12);
      }
    }

    const char *HoldName(int hold)
    {
      return hold == PadLayout::Pair ? "pair" : "one Joy-Con";
    }

    std::atomic<int> s_guestHold{ PadLayout::Pair };
    std::atomic<bool> s_guestPad{ false };

    void Pad(const GuestPad *pad)
    {
      if (pad->connected)
        s_guestHold = pad->hold;
      s_guestPad = pad->connected;
      guest_copy_pad(pad);
    }

    CabinetSetup::Link Place(int cabinet)
    {
      return cabinet == 0 ? CabinetSetup::Link::First : CabinetSetup::Link::Second;
    }
  }

  void AddSettings(Util::Config::Node *config)
  {
    config->Set(kSetting, false, "GameShare");
  }

  void SmallPicture(Util::Config::Node &config, bool on)
  {
    static int before[3] = {};            // width, height and samples per dot, or 0
    static const char *const keys[] = { "XResolution", "YResolution", "Supersampling" };
    if (!on)
    {
      for (int i = 0; i < 3; i++)
      {
        if (before[i])
          config.Get(keys[i]).SetValue(before[i]);
        before[i] = 0;
      }
      return;
    }
    const int width = config["XResolution"].ValueAsDefault<int>(1280), height = config["YResolution"].ValueAsDefault<int>(720);
    const int samples = config["Supersampling"].ValueAsDefault<int>(1);
    if (height > 720)
    {
      before[0] = width;
      before[1] = height;
      config.Get("XResolution").SetValue(1280);
      config.Get("YResolution").SetValue(720);
    }
    if (samples > 1)
    {
      before[2] = samples;
      config.Get("Supersampling").SetValue(1);
    }
    InfoLog("GameShare: this console's picture is %dx%d (%dx%d when playing alone)", height > 720 ? 1280 : width, height > 720 ? 720 : height, width, height);
  }

  bool CanLink(const Game &game)
  {
    if (game.platform == Game::PLATFORM_MODEL2)
      return Model2Cabinet::CanLink(game);
    return game.platform == Game::PLATFORM_MODEL3 && game.netboard_present && game.stepping != "1.0" &&
           LibretroNvramSettings::GetSettingInfo(&game, LibretroNvramSettings::Setting::LinkMode) != nullptr;
  }

  bool Wanted(const Util::Config::Node &config, const Game &game)
  {
    return config[kSetting].ValueAsDefault<bool>(false) && CanLink(game);
  }

  void DrawSetting(Util::Config::Node &config)
  {
    bool on = config[kSetting].ValueAsDefault<bool>(false);
    const bool can = GuestConsole::Supported();
    // (COMPATIBILITY.md has all the games in which two cabinets can be linked)
    const char *text = !can ? "This build was made with a libounce that is too old for it. Update the Switch 2 devkit, then build again." :
      on ? "The racing games, Manx TT, Motor Raid, Spikeout and Virtual-On ask for a second Switch before they start. "
           "With one, both pictures are 720p. Start Model3NX2 from a game that has GameShare itself." :
           "Two Switches as two linked cabinets, each with its own screen. The second one needs neither the game nor homebrew.";
    ImGui::BeginDisabled(!can);
    if (Rows::Switch("GameShare in linked cabinet games", &on, text))
      config.Set(kSetting, on);
    ImGui::EndDisabled();
  }

  void Prepare(const Game &game)
  {
    if (!GuestConsole::Supported())
      return;
    Handover::GameShareUsed();
    const char *problem = game.platform == Game::PLATFORM_MODEL3 ? guest_copy_prepare() : nullptr;
    s_noCopy = problem ? problem : "";
    s_prepared = true;
  }

  bool Invite(SDL_Window *window, const Util::Config::Node &config, const Game &game, bool &running)
  {
    running = true;
    if (s_phase != Phase::Off)
      return true;
    const bool open = ControlsScreen::IsOpen();
    InfoLog("GameShare: %s as two linked cabinets", game.title.c_str());
    GuestConsole::Callbacks callbacks;
    callbacks.log = Log;
    callbacks.pad = Pad;
    callbacks.sound = guest_copy_sound;

    bool joined = false;
    for (;;)
    {
      std::string problem = s_noCopy;
      if (problem.empty())
      {
        const int answer = Ask(window, config, [&](ImDrawList *draw, const ImVec2 &size, float s, bool leftOne) {
          PaintInvite(draw, size, s, game.title, leftOne, false);
        });
        running = answer >= 0;
        if (answer != 1)
        {
          InfoLog("GameShare: playing alone");
          break;
        }
        ControlsScreen::Canvas(window, config, [&](ImDrawList *draw, const ImVec2 &size, float s) { PaintInvite(draw, size, s, game.title, false, true); });
        const GuestConsole::Outcome outcome = GuestConsole::Invite(callbacks, problem);
        joined = outcome == GuestConsole::Outcome::Joined;
        if (joined)
          break;
        const bool clean = GuestConsole::Close();
        if (outcome == GuestConsole::Outcome::Cancelled && clean)
          continue;                     // back to the instructions
        if (outcome == GuestConsole::Outcome::Cancelled)
          problem = "The system did not give back everything after the search.";
        if (outcome == GuestConsole::Outcome::NoWireless)
          problem += "\n\nYou can also play alone now.";
        else
          problem += "\n\nModel3NX2 has to be started from a game that has GameShare itself, such as Orbitals: hold R while "
                   "you start that game. From other games, or from the Album, it is not expected to work.\n\n"
                   "You can play alone now. Log/Supermodel.log on the SD card has the details.";
        if (!clean)
          s_noCopy = problem;           // no second try on top of that
      }
      const int answer = Ask(window, config, [&](ImDrawList *draw, const ImVec2 &size, float s, bool leftOne) {
        PaintProblem(draw, size, s, game.title, problem, leftOne, s_noCopy.empty());
      });
      running = answer >= 0;
      if (answer != 0 || !s_noCopy.empty())
      {
        InfoLog("GameShare: playing alone");
        break;
      }
    }

    if (joined)
    {
      s_phase = Phase::Invited;
      s_link = new CabinetLink;
      CabinetLink::Use(s_link, 0);
      s_paused = s_wasConnected = s_wasLinked = s_toldFailed = s_toldSteps = s_toldApart = false;
      s_frames = s_apart = s_quietUntil = 0;
      // While the game loads, the other player sees the buttons. Wait a moment
      // for the controller.
      for (int i = 0; i < 40 && !s_guestPad; i++)
        SDL_Delay(25);
      InfoLog("GameShare: the other player's controller: %s", s_guestPad ? HoldName(s_guestHold) : "none yet");
      std::vector<uint8_t> pixels;
      if (ControlsScreen::Picture(window, config, game, PadLayout::Hold(int(s_guestHold)), kGuestWidth, kGuestHeight, pixels))
        GuestConsole::Picture(pixels.data(), 0, kGuestWidth, true);
    }
    if (!open)
      ControlsScreen::Close();
    if (!joined)
      Stop();
    return joined;
  }

  bool Active()
  {
    return s_phase != Phase::Off;
  }

  void Load(const Game &game, const Util::Config::Node &config, const ROMSet &roms, const char *music)
  {
    if (s_phase != Phase::Invited)
      return;
    GuestSetup setup = {};
    setup.game = &game;
    setup.config = &config;
    setup.roms = &roms;
    setup.music = music;
    setup.link = s_link;
    // The second copy draws with a context of its own on the same display
    const EGLDisplay display = eglGetCurrentDisplay();
    EGLint id = 0;
    if (!eglQueryContext(display, eglGetCurrentContext(), EGL_CONFIG_ID, &id))
      ErrorLog("GameShare: the window's OpenGL configuration is not known (%04X)", unsigned(eglGetError()));
    setup.display = display;
    setup.configId = id;
    setup.scale3D = kScale3D;
    setup.log = CopyLog;
    setup.picture = CopyPicture;
    s_place = PlaceOfGuest(config["Stretch"].ValueAsDefault<bool>(false), config["WideScreen"].ValueAsDefault<bool>(false));
    s_art = -1;
    s_phase = Phase::Loading;
    if (!guest_copy_start(&setup))
      ErrorLog("GameShare: the second copy of the emulator did not start");
  }

  bool Loaded()
  {
    if (s_phase != Phase::Loading)
      return false;
    if (guest_copy_loaded())
      return true;
    ErrorLog("GameShare: the second cabinet has no game");
    return false;
  }

  std::string GiveCabinets(const Game &game, const std::string &folder)
  {
    const std::string alone = folder + game.name + ".nv";
    if (s_phase != Phase::Loading)
      return alone;
    std::vector<uint8_t> data;
    {
      std::ifstream in(alone, std::ios::binary);
      data.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    auto write = [&data](const std::string &file) {
      std::ofstream out(file, std::ios::binary | std::ios::trunc);
      out.write(reinterpret_cast<const char *>(data.data()), std::streamsize(data.size()));
      out.close();
      return !out.fail();
    };

    if (game.platform == Game::PLATFORM_MODEL2)
    {
      const std::string files[2] = { folder + "GameShare/" + game.name + "-1.nv", folder + "GameShare/" + game.name + "-2.nv" };
      for (const std::string &file : files)
      {
        if (std::ifstream(file) || data.empty())
          continue;                     // kept from last time, or the game makes them
        if (!write(file))
          ErrorLog("GameShare: '%s' could not be written", file.c_str());
      }
      guest_copy_nvram(files[1].c_str());
      return files[0];
    }

    const std::string copy = folder + "GameShare/" + game.name + ".nv";
    const CabinetSetup::Result result = CabinetSetup::Apply(game, data, Place(1));
    const bool fine = result != CabinetSetup::Result::BadFile && result != CabinetSetup::Result::NotNeeded && write(copy);
    if (!fine)
      ErrorLog("GameShare: no settings for the second cabinet ('%s' from '%s')", copy.c_str(), alone.c_str());
    guest_copy_nvram(copy.c_str());
    return alone;
  }

  void Go(const Util::Config::Node &config, IEmulator *emulator)
  {
    if (s_phase != Phase::Loading)
      return;
    SendArt(config);
    s_model2 = dynamic_cast<CModel2 *>(emulator);
    if (s_model2)
    {
      s_cabinet.reset(new Model2Cabinet(s_model2, 0));
      s_cabinet->Start();
    }
    s_phase = Phase::Playing;
    guest_copy_go();
    InfoLog("GameShare: both cabinets are on");
  }

  void Pause(bool paused)
  {
    if (s_phase != Phase::Playing || paused == s_paused)
      return;
    s_paused = paused;
    s_link->SetPaused(paused);
    guest_copy_pause(paused);
    GuestConsole::Dim(paused);
  }

  namespace
  {
    const char *RoleName(int cabinet)
    {
      switch (s_link->GetRole(cabinet))
      {
      case CabinetLink::Role::Master: return "MASTER";
      case CabinetLink::Role::Slave:  return "SLAVE";
      default:                        return "not linked";
      }
    }

    // The two cabinets of a Model 2 game: sets them up, and tells the players
    // if they have to do something
    std::string UpdateModel2(bool test, int &seconds)
    {
      if (s_cabinet->Frame())
      {
        s_model2->PauseThreads();
        s_model2->Reset();
        s_model2->ResumeThreads();
      }
      if (s_frames % 600 == 0)
        InfoLog("GameShare: as their games see it, cabinet 1 is %s, cabinet 2 is %s", RoleName(0), RoleName(1));
      if (s_link->Together())
      {
        s_apart = 0;
        return "";
      }
      const int first = s_cabinet->GetState(), second = guest_copy_cabinet();
      if (first == Model2Cabinet::Working || second == Model2Cabinet::Working)
      {
        s_apart = 0;
        return "";
      }
      s_apart++;
      if (s_frames < s_quietUntil)
        return "";
      const Game &game = s_model2->GetGame();
      const std::string steps = std::string("Test menu, on both consoles: click the right stick.\n") + Model2Cabinet::Steps(game) + ".\nThen leave the menu with EXIT. It is kept for the next time.";
      constexpr int kSecond = 60, kSoon = 5 * kSecond, kLate = 75 * kSecond;
      if ((first == Model2Cabinet::ByHand || second == Model2Cabinet::ByHand) && ((!s_toldSteps && s_apart > kSoon) || test))
      {
        s_toldSteps = true;
        s_quietUntil = s_frames + 25 * kSecond;
        seconds = 25;
        return "These two cabinets have to be linked by hand, once.\n" + steps;
      }
      if (!s_wasLinked && !s_toldApart && s_apart > kLate)
      {
        s_toldApart = true;
        s_quietUntil = s_frames + 20 * kSecond;
        seconds = 20;
        InfoLog("GameShare: not linked after %d seconds: cabinet 1 is %s, cabinet 2 is %s", s_apart / kSecond, RoleName(0), RoleName(1));
        return "The two cabinets have not found each other yet.\n" + steps;
      }
      return "";
    }
  }

  std::string Update(const Util::Config::Node &config, bool test, int &seconds)
  {
    if (s_phase != Phase::Playing)
      return "";
    seconds = 6;
    s_frames++;
    SendArt(config);                    // changed in the pause menu
    if (s_frames % 600 == 0)
      InfoLog("GameShare: %s, %u frames together, waited for the other cabinet %.1f ms per frame", s_link->Together() ? "linked" : "not linked",
              s_link->Frames(), s_link->TakeWaited(0) / 600.0f);
    if (s_model2 && !s_paused)
    {
      const std::string news = UpdateModel2(test, seconds);
      if (!news.empty())
        return news;
    }
    const int state = guest_copy_state();
    if ((state == GuestFailed || state == GuestStopped) && !s_toldFailed)
    {
      s_toldFailed = true;
      return "The second cabinet has stopped. Log/Supermodel.log on the SD card says why.";
    }
    const bool linked = s_link->Together();
    if (linked && !s_wasLinked)
    {
      s_wasLinked = true;
      InfoLog("GameShare: the two cabinets are linked");
      return "The two cabinets are linked. Start on both to play together.";
    }
    const bool connected = GuestConsole::Connected();
    if (connected != s_wasConnected)
    {
      s_wasConnected = connected;
      const std::string name = GuestConsole::Name(), who = name.empty() ? "The other player" : name;
      if (connected)
        return who + " is at cabinet 2.";
      return who + " has left. Cabinet 2 goes on without a driver.\nTo play together again, leave the game and start it anew.";
    }
    return "";
  }

  void Stop()
  {
    if (s_phase != Phase::Off)
    {
      InfoLog("GameShare: ending the second cabinet");
      s_link->Close();
    }
    if (s_cabinet)
      s_cabinet->Report();
    s_cabinet.reset();
    s_model2 = nullptr;
    if (s_phase != Phase::Off || s_prepared)
      guest_copy_stop();
    s_prepared = false;
    if (s_phase != Phase::Off && !GuestConsole::Close())
      ErrorLog("GameShare: the system still holds memory of this program. If it does not come back to the game list, close it from the HOME Menu.");
    CabinetLink::Use(nullptr, 0);
    s_phase = Phase::Off;
  }
}

#endif // __SWITCH2__
