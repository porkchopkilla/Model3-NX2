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
 * InGameMenu.cpp
 *
 * Pause menu of the Switch build (see InGameMenu.h).
 */

#include "InGameMenu.h"

#include <switch.h>
#include <GL/glew.h>
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include "SwitchPlatform.h"
#ifdef __SWITCH2__
#include "SwitchAim.h"
#include "SwitchPads.h"
#include "Game.h"
#include "Themes.h"
#include "ControlsScreen.h"
#include "GameButtons.h"
#endif
#include "Pkgs/imgui/imgui.h"
#include "Pkgs/imgui/imgui_impl_opengl3.h"

namespace InGameMenu
{
  namespace
  {
    enum class Kind { Command, Settings, Slot, State, Controls };
    struct Item { const char *label; Action action; Kind kind; };
    std::vector<Item> s_items;
    AimOptions s_aim;

    int s_slot = 0;
    int s_selected = 0;
#ifdef __SWITCH2__
    const Game *s_game = nullptr;       // that is running
    bool s_controls = false;            // its controls are on the whole screen
#endif

    void BuildItems()
    {
#ifdef __SWITCH2__
      // Only what is needed while playing. The rest is in the settings.
      s_items = { { "Back to the game", Action::Cancel, Kind::Command },
                  { "Save state", Action::SaveState, Kind::State },
                  { "Load state", Action::LoadState, Kind::State } };
      if (s_game)
        s_items.push_back({ "Show the controls", Action::None, Kind::Controls });
      s_items.push_back({ "Settings", Action::None, Kind::Settings });
      s_items.push_back({ "Change controllers", Action::ChangeControllers, Kind::Command });
      s_items.push_back({ "Exit to the game list", Action::Exit, Kind::Command });
#else
      s_items = { { "Save State", Action::SaveState, Kind::Command },
                  { "Load State", Action::LoadState, Kind::Command },
                  { "Save slot", Action::SlotChanged, Kind::Slot },
                  { "Exit to the game list", Action::Exit, Kind::Command },
                  { "Quit " SWITCH_APP_NAME, Action::Quit, Kind::Command },
                  { "Back to the game", Action::Cancel, Kind::Command } };
#endif
    }

    bool ItemEnabled(int i);

    std::string ItemText(const Item &item)
    {
      return item.kind == Kind::Slot ? std::string(item.label) + ": " + std::to_string(s_slot) : item.label;
    }

    ImGuiContext *s_ctx = nullptr;
    bool s_open = false;
    bool s_hasSaveState = false;
    Action s_pending = Action::None;   // chosen, waiting for the buttons to be released

    std::string s_message;
    uint64_t s_messageEnd = 0;          // SDL performance counter

    // Where the lines of the menu were drawn last, in window pixels
    struct Box { float x0, y0, x1, y1; int line; };
    std::vector<Box> s_boxes;

    constexpr u64 kMenuButtons =
      HidNpadButton_A | HidNpadButton_B | HidNpadButton_X | HidNpadButton_Y |
      HidNpadButton_Plus | HidNpadButton_Minus | HidNpadButton_L | HidNpadButton_R |
      HidNpadButton_ZL | HidNpadButton_ZR | HidNpadButton_Up | HidNpadButton_Down |
      HidNpadButton_Left | HidNpadButton_Right | HidNpadButton_StickL | HidNpadButton_StickR;

    // What the players did since the last frame
    struct Controls
    {
      int down = 0;             // lines to move
      int right = 0;            // steps to change a value
      int slot = 0;
      bool confirm = false;
      bool back = false;
      int clicked = -1;         // line clicked with a pointer
      bool held = false;        // a button is down
    };

#ifdef __SWITCH2__
    // A direction that is held moves again after a while
    struct Repeat
    {
      int direction = 0;
      int updates = 0;

      int Step(int now)
      {
        if (now != direction)
        {
          direction = now;
          updates = 0;
          return now;
        }
        return now && ++updates >= 24 && updates % 6 == 0 ? now : 0;
      }
    };

    struct Player
    {
      Repeat vertical, horizontal;
      bool mouseButton = false;
      bool pointer = false;
      float x = 0.0f, y = 0.0f;   // of the pointer, in window pixels
      int over = -1;              // line under it
    };
    Player s_players[SwitchPads::kPlayers];

    void Directions(const SwitchPads::View &view, int &right, int &down)
    {
      float x = view.stickX, y = view.stickY;
      if (s_aim.sideways)
        PadLayout::TurnSideways(view.hold, x, y);
      const bool sideMove = std::fabs(x) > std::fabs(y);
      right = !sideMove || std::fabs(x) < 0.55f ? 0 : x > 0.0f ? 1 : -1;
      down = sideMove || std::fabs(y) < 0.55f ? 0 : y > 0.0f ? -1 : 1;
      // On one Joy-Con the four buttons confirm and go back
      if (view.hold == PadLayout::Pair)
      {
        if (view.held & (PadLayout::Left | PadLayout::Right))
          right = view.held & PadLayout::Right ? 1 : -1;
        if (view.held & (PadLayout::Up | PadLayout::Down))
          down = view.held & PadLayout::Down ? 1 : -1;
      }
    }

    int LineAt(float x, float y)
    {
      for (const Box &b : s_boxes)
      {
        if (x >= b.x0 && x < b.x1 && y >= b.y0 && y < b.y1)
          return b.line;
      }
      return -1;
    }

    // Nothing that is held when the menu opens counts as pressed
    void StartControls()
    {
      for (int p = 0; p < SwitchPads::kPlayers; p++)
      {
        Player &player = s_players[p];
        player = Player();
        Directions(SwitchPads::Get(p), player.horizontal.direction, player.vertical.direction);
        player.horizontal.updates = player.vertical.updates = -1000000;
        player.mouseButton = SwitchAim::MouseButton(p);
      }
    }

    Controls ReadControls()
    {
      Controls c;
      for (int p = 0; p < SwitchPads::kPlayers; p++)
      {
        const SwitchPads::View &view = SwitchPads::Get(p);
        Player &player = s_players[p];
        if (!view.connected)
        {
          player.pointer = false;
          player.over = -1;
          continue;
        }

        const bool leftAlone = view.hold == PadLayout::LeftAlone;
        c.confirm |= (view.down & (leftAlone ? PadLayout::Right : PadLayout::A)) != 0;
        c.back |= (view.down & (leftAlone ? PadLayout::Down : PadLayout::B)) != 0;

        int right, down;
        Directions(view, right, down);
        c.right += player.horizontal.Step(right);
        c.down += player.vertical.Step(down);

        const bool mouse = SwitchAim::MouseInUse(p);
        if (view.hold == PadLayout::Pair && !mouse)
          c.slot += view.down & PadLayout::R ? 1 : view.down & PadLayout::L ? -1 : 0;

        // The pointer goes where this player aims. It takes the selection only
        // when it reaches another line, so the stick still works.
        float x, y;
        player.pointer = SwitchAim::Get(p, x, y);
        if (player.pointer)
        {
          player.x = s_aim.picture[0] + x * s_aim.picture[2];
          player.y = s_aim.picture[1] + y * s_aim.picture[3];
          const int over = LineAt(player.x, player.y);
          if (over >= 0 && over != player.over)
            s_selected = over;
          player.over = over;
        }
        else
          player.over = -1;

        const uint64_t triggers = PadLayout::ZL | PadLayout::ZR | (mouse ? PadLayout::L | PadLayout::R : 0);
        const bool button = SwitchAim::MouseButton(p);
        if (player.pointer && ((view.down & triggers) || (button && !player.mouseButton)))
          c.clicked = player.over;
        player.mouseButton = button;

        if (!mouse && (view.down & (PadLayout::StickL | PadLayout::StickR)))
          SwitchAim::Center(p);
        c.held |= (view.held & kMenuButtons) || button;
      }
      return c;
    }

    // The settings: a list of pages, and the pages
    enum class Level { Root, Pages, Page };
    Level s_level = Level::Root;
    GameSettings::Page s_page = GameSettings::Video;
    Util::Config::Node *s_config = nullptr;
    GameSettings::Context s_context;
    unsigned s_effects = 0;
    int s_first = 0;              // the first line that is shown

    // Waiting for a button to use for an action
    enum class Listen { No, Release, Press, ReleaseAgain } s_listen = Listen::No;
    int s_listenAction = 0;
    int s_listenUpdates = 0;
    std::string s_note;           // what a new button did to others
    constexpr int kListenUpdates = 6 * 60;

    std::vector<GameSettings::Page> Pages()
    {
      std::vector<GameSettings::Page> pages;
      for (int p = 0; p < GameSettings::PageCount; p++)
      {
        if (GameSettings::HasPage(GameSettings::Page(p), s_context))
          pages.push_back(GameSettings::Page(p));
      }
      return pages;
    }

    std::vector<GameSettings::Line> SettingLines()
    {
      if (s_level == Level::Page)
        return GameSettings::Lines(s_page, *s_config, s_context);
      std::vector<GameSettings::Line> lines;
      for (const GameSettings::Page page : Pages())
        lines.push_back({ int(page), GameSettings::PageName(page), "", "", true });
      return lines;
    }

    void Enter(Level level, int selected)
    {
      s_level = level;
      s_selected = selected;
      s_first = 0;
      s_boxes.clear();
      s_note.clear();
      for (Player &player : s_players)
        player.over = -1;
    }

    // The menu must not see the button that is chosen, nor the one that opened
    // the question
    Action UpdateListening()
    {
      const SwitchPads::View &view = SwitchPads::Get(0);
      switch (s_listen)
      {
      case Listen::Release:
        if (!SwitchPads::AnyHeld())
        {
          s_listen = Listen::Press;
          s_listenUpdates = 0;
        }
        break;
      case Listen::Press:
        if (const uint64_t button = PadLayout::FirstButton(view.held & PadLayout::Buttons(view.hold)))
        {
          s_listen = Listen::ReleaseAgain;
          const unsigned effects = GameSettings::SetButton(s_listenAction, button, *s_config, s_context, s_note);
          s_effects |= effects;
          return effects ? Action::SettingChanged : Action::None;
        }
        if (++s_listenUpdates > kListenUpdates)
          s_listen = Listen::ReleaseAgain;
        break;
      case Listen::ReleaseAgain:
        if (!SwitchPads::AnyHeld())
        {
          s_listen = Listen::No;
          StartControls();
        }
        break;
      default:
        break;
      }
      return Action::None;
    }

    // Calibrating the gyro: the controller lies still for a moment, then the
    // player points at the middle of the screen
    enum class Gyro { No, Release, Still, Point, Done } s_gyro = Gyro::No;

    Action UpdateSettings(const Controls &c)
    {
      s_context.hold = SwitchPads::Get(0).hold;
      std::vector<GameSettings::Line> lines = SettingLines();
      const int count = int(lines.size());
      s_selected = std::clamp(s_selected, 0, std::max(0, count - 1));
      if (c.down && count)
      {
        s_selected = ((s_selected + c.down) % count + count) % count;
        s_note.clear();
      }
      if (c.clicked >= 0 && c.clicked < count)
        s_selected = c.clicked;
      const bool chosen = c.confirm || c.clicked >= 0;

      if (c.back)
      {
        if (s_level == Level::Pages)
        {
          int line = 0;
          for (size_t i = 0; i < s_items.size(); i++)
            line = s_items[i].kind == Kind::Settings ? int(i) : line;
          Enter(Level::Root, line);
        }
        else
        {
          const std::vector<GameSettings::Page> pages = Pages();
          Enter(Level::Pages, int(std::find(pages.begin(), pages.end(), s_page) - pages.begin()));
        }
        return Action::None;
      }

      if (s_level == Level::Pages)
      {
        if (chosen && count)
        {
          s_page = GameSettings::Page(lines[size_t(s_selected)].id);
          Enter(Level::Page, 0);
        }
        return Action::None;
      }

      if (c.slot)                 // L and R: the page before or after
      {
        const std::vector<GameSettings::Page> pages = Pages();
        const int at = int(std::find(pages.begin(), pages.end(), s_page) - pages.begin());
        s_page = pages[(size_t(at) + pages.size() + size_t(c.slot + int(pages.size()))) % pages.size()];
        Enter(Level::Page, 0);
        return Action::None;
      }

      if (!count || (!chosen && !c.right))
        return Action::None;
      const GameSettings::Line &line = lines[size_t(s_selected)];
      if (!line.enabled)
        return Action::None;
      if (s_page == GameSettings::Buttons && line.id != GameSettings::kPreset)
      {
        if (chosen)
        {
          s_note.clear();
          s_listenAction = line.id;
          s_listen = Listen::Release;
        }
        return Action::None;
      }
      if (s_page == GameSettings::Buttons && !chosen)
        return Action::None;
      const unsigned effects = GameSettings::Change(s_page, line.id, !chosen && c.right < 0 ? -1 : 1, *s_config, s_context);
      if (effects & GameSettings::Calibrate)
      {
        s_gyro = Gyro::Release;       // and back to this page
        return Action::None;
      }
      if (effects & GameSettings::Match)
      {
        Enter(Level::Root, 0);
        s_pending = Action::MatchCircle;
        return Action::None;
      }
      s_effects |= effects;
      return Action::SettingChanged;
    }

    bool s_gyroPart[SwitchPads::kPlayers] = {};   // still has to point

    bool ConfirmPressed(int player)
    {
      const SwitchPads::View &view = SwitchPads::Get(player);
      const uint64_t buttons = view.hold == PadLayout::LeftAlone ? PadLayout::Right | PadLayout::ZL | PadLayout::L : PadLayout::A | PadLayout::ZL | PadLayout::ZR | PadLayout::L | PadLayout::R;
      return view.connected && (view.down & buttons);
    }

    bool BackPressed()
    {
      for (int p = 0; p < SwitchPads::kPlayers; p++)
      {
        const SwitchPads::View &view = SwitchPads::Get(p);
        if (view.connected && (view.down & (view.hold == PadLayout::LeftAlone ? PadLayout::Down : PadLayout::B)))
          return true;
      }
      return false;
    }

    Action UpdateGyro()
    {
      Action action = Action::None;
      switch (s_gyro)
      {
      case Gyro::Release:
        if (!SwitchPads::AnyHeld())
        {
          SwitchAim::StartCalibration();
          s_gyro = Gyro::Still;
          s_message.clear();
        }
        break;
      case Gyro::Still:
      {
        const SwitchAim::Calibration state = SwitchAim::CalibrationState();
        if (BackPressed())
        {
          SwitchAim::EndCalibration();
          s_gyro = Gyro::Done;
          break;
        }
        if (state == SwitchAim::Calibration::Running)
          break;
        bool any = false;
        for (int p = 0; p < SwitchPads::kPlayers; p++)
        {
          const bool done = SwitchAim::CalibrationProgress(p) >= 1.0f;
          any |= done;
          s_gyroPart[p] = done;         // the way it lay is seldom the direction of the screen
        }
        const auto zeros = SwitchAim::EndCalibration();
        if (!any)
        {
          ShowMessage(state == SwitchAim::Calibration::Failed ? "It was not still long enough. Nothing has changed." : "The gyro does not answer");
          s_gyro = Gyro::Done;
          break;
        }
        for (const auto &zero : zeros)
          GameSettings::SetText(zero.first, zero.second, *s_config);
        s_effects |= GameSettings::Aiming;
        action = Action::SettingChanged;
        s_gyro = Gyro::Point;
        break;
      }
      case Gyro::Point:
      {
        bool waiting = false;
        for (int p = 0; p < SwitchPads::kPlayers; p++)
        {
          if (s_gyroPart[p] && (ConfirmPressed(p) || !SwitchPads::Get(p).connected))
          {
            SwitchAim::Shot(p);
            s_gyroPart[p] = false;
          }
          waiting |= s_gyroPart[p];
        }
        if (!waiting || BackPressed())
        {
          ShowMessage("The gyro is calibrated");
          s_gyro = Gyro::Done;
        }
        break;
      }
      case Gyro::Done:              // the menu must not see the last button
        if (!SwitchPads::AnyHeld())
        {
          s_gyro = Gyro::No;
          StartControls();
        }
        break;
      default:
        break;
      }
      return action;
    }

    /*
     * Before the game goes on: a target in the middle of the picture. One shot
     * at it tells where the middle is, and how much the gyro has wandered since
     * the last time. It stays until everybody who aims with a gyro has shot, or
     * for ten seconds. Nobody does: it does not come. See ControlsScreen.h.
     */
    enum class Target { No, Shoot, Release } s_target = Target::No;
    ControlsScreen::AimStep s_step;
    Action s_targetAfter = Action::None;
    uint64_t s_targetEnd = 0;       // SDL performance counter
    uint64_t s_targetShown = 0;     // until then "P1 READY" is to be seen

    uint64_t InSeconds(double seconds)
    {
      return SDL_GetPerformanceCounter() + uint64_t(seconds * double(SDL_GetPerformanceFrequency()));
    }

    float TargetLeft()              // seconds
    {
      const uint64_t now = SDL_GetPerformanceCounter();
      return now >= s_targetEnd ? 0.0f : float(double(s_targetEnd - now) / double(SDL_GetPerformanceFrequency()));
    }

    bool StartTarget(Action after)
    {
      if (!s_aim.show || !s_config || !(*s_config)["AimTarget"].ValueAsDefault<bool>(true))
        return false;
      s_step = ControlsScreen::AimStep();
      s_step.Join(s_aim.gunGame);
      for (int p = 0; p < SwitchPads::kPlayers; p++)
      {
        // The console's own screen is always right in front of it
        if (SwitchPads::Get(p).connected && SwitchAim::InHandheld(p) && SwitchAim::WantsCenter(p))
          SwitchAim::Center(p);
        s_step.done[p] = s_step.joined[p] && !SwitchAim::WantsCenter(p);
      }
      if (s_step.Waiting() < 0)
        return false;
      s_target = Target::Shoot;
      s_targetAfter = after;
      s_targetEnd = InSeconds(ControlsScreen::AimStep::kSeconds);
      s_targetShown = 0;
      s_boxes.clear();
      return true;
    }

    // Returns what was chosen in the menu, when it is over
    Action UpdateTarget()
    {
      using ControlsScreen::AimStep;
      if (s_target == Target::Shoot)
      {
        const bool someone = s_step.Someone();
        bool skip = false;
        s_step.Join(s_aim.gunGame);
        for (int p = 0; p < SwitchPads::kPlayers; p++)
        {
          const SwitchPads::View &view = SwitchPads::Get(p);
          if (s_step.joined[p] && (view.down & AimStep::ShotButtons(view.hold)))
          {
            SwitchAim::Shot(p);
            s_step.done[p] = true;
            s_targetShown = InSeconds(0.5);
          }
          else
            skip |= view.connected && someone && (view.down & AimStep::SkipButtons(view.hold));
        }
        if (s_step.Waiting() >= 0 && !skip && TargetLeft() > 0.0f)
          return Action::None;
        s_step.Log();
        s_target = Target::Release;
        s_targetEnd = InSeconds(1.0);
      }
      // The game must not see the shot. It does not wait longer than a second.
      if (SwitchPads::AnyHeld() && TargetLeft() > 0.0f)
        return Action::None;
      if (s_step.Waiting() < 0 && SDL_GetPerformanceCounter() < s_targetShown)
        return Action::None;
      s_target = Target::No;
      s_open = false;
      return s_targetAfter;
    }

    void DrawTarget(const ImVec2 &screen)
    {
      ImDrawList *draw = ImGui::GetForegroundDrawList();
      ImGui::GetBackgroundDrawList()->AddRectFilled(ImVec2(0, 0), screen, IM_COL32(0, 0, 0, 120));
      const float s = screen.y / 720.0f, unit = ImGui::GetFontSize();
      const ImVec2 middle(s_aim.picture[0] + s_aim.picture[2] * 0.5f, s_aim.picture[1] + s_aim.picture[3] * 0.5f);
      const float time = float(double(SDL_GetPerformanceCounter() % (SDL_GetPerformanceFrequency() * 1000)) / double(SDL_GetPerformanceFrequency()));
      ControlsScreen::DrawAimStep(draw, middle, unit, s, time, s_step, screen.y - 44.0f * s, 1.5f);
      if (s_target == Target::Shoot)
        ControlsScreen::DrawAimFoot(draw, middle.x, middle.y + 194.0f * s, unit, s, s_step, std::max(int(std::ceil(TargetLeft())), 1));
    }

    struct Hint { std::string key, text; };
    void DrawHints(const std::vector<Hint> &hints);
    void DrawTitle(const char *text);

    void DrawGyro()
    {
      DrawTitle("Calibrate the gyro");
      const float width = ImGui::CalcTextSize("Put the controller on a table and let go of it.").x;
      const bool handheld = SwitchAim::InHandheld(0) || SwitchAim::InHandheld(1);
      ImGui::Dummy(ImVec2(width, 0.0f));
      if (s_gyro == Gyro::Point)
      {
        ImGui::TextUnformatted(handheld ? "Done. Now hold the console as you play\nand press A or the trigger."
                                        : "Done. Now pick it up, point at the middle\nof the screen and press A or the trigger.");
        ImGui::Dummy(ImVec2(0.0f, ImGui::GetTextLineHeight() * 0.5f));
        for (int p = 0; p < SwitchPads::kPlayers; p++)
        {
          if (s_gyroPart[p])
            ImGui::TextDisabled("Waiting for player %d", p + 1);
        }
      }
      else
      {
        const bool remote = SwitchAim::LikeRemote(0) || SwitchAim::LikeRemote(1);
        if (remote)
          ImGui::TextUnformatted("Lay the Joy-Con flat on a hard table, ZL or ZR\ntowards the screen, and let go for five seconds.\nOn something soft it takes a little longer.");
        else
          ImGui::Text("Put the %s on a hard table and let go of\nit. It has to lie still for five seconds.", handheld ? "console" : "controller");
        ImGui::Dummy(ImVec2(0.0f, ImGui::GetTextLineHeight() * 0.5f));
        for (int p = 0; p < SwitchPads::kPlayers; p++)
        {
          const float progress = s_gyro == Gyro::Still ? SwitchAim::CalibrationProgress(p) : -1.0f;
          if (progress < 0.0f)
            continue;
          const std::string text = "Player " + std::to_string(p + 1) + (progress >= 1.0f ? ": done" : progress > 0.1f ? ": still..." : ": moving");
          ImGui::ProgressBar(progress, ImVec2(width, 0.0f), text.c_str());
        }
      }
      ImGui::Dummy(ImVec2(0.0f, ImGui::GetFontSize() * 0.2f));
      const bool left = SwitchPads::Get(0).hold == PadLayout::LeftAlone;
      DrawHints({ { left ? "Down" : "B", s_gyro == Gyro::Point ? "Back to the menu" : "Cancel" } });
    }

    // What the buttons do, for the controller of the first player there is
    std::vector<Hint> Hints()
    {
      const SwitchPads::View &view = SwitchPads::Get(SwitchPads::Get(0).connected ? 0 : 1);
      const bool left = view.hold == PadLayout::LeftAlone, pair = view.hold == PadLayout::Pair;
      std::vector<Hint> hints = { { left ? "Right" : "A", "Choose" }, { left ? "Down" : "B", "Back" } };
      if (s_level == Level::Page && s_page != GameSettings::Buttons)
        hints[0] = { "< >", "Change" };
      if (s_level == Level::Page && pair)
        hints.push_back({ "L/R", "Other page" });
      if (s_level == Level::Root && !s_aim.linked)
        hints.push_back({ pair ? "L/R" : "< >", "Slot" });
      for (const Player &player : s_players)
      {
        if (player.pointer)
        {
          hints.push_back({ "Stick", "Center" });
          break;
        }
      }
      return hints;
    }

    float HintsWidth(const std::vector<Hint> &hints)
    {
      const float unit = ImGui::GetFontSize();
      float width = 0.0f;
      for (const Hint &hint : hints)
        width += Themes::KeyWidth(hint.key.c_str()) + unit * 0.35f + ImGui::CalcTextSize(hint.text.c_str()).x + unit;
      return width - unit;
    }

    void DrawHints(const std::vector<Hint> &hints)
    {
      const float unit = ImGui::GetFontSize(), height = unit * 1.4f;
      const ImVec2 p = ImGui::GetCursorScreenPos();
      ImDrawList *draw = ImGui::GetWindowDrawList();
      float x = p.x;
      for (const Hint &hint : hints)
      {
        x += Themes::DrawKey(draw, x, p.y + height * 0.5f, hint.key.c_str()) + unit * 0.35f;
        draw->AddText(ImVec2(x, p.y + (height - unit) * 0.5f), Themes::Get32(Themes::Colour::Dim), hint.text.c_str());
        x += ImGui::CalcTextSize(hint.text.c_str()).x + unit;
      }
      ImGui::Dummy(ImVec2(std::max(x - unit - p.x, 1.0f), height));
    }

    float RowHeight()
    {
      return std::floor(ImGui::GetFontSize() * 1.45f);
    }

    // A line of the menu, which a pointer can choose
    void DrawRow(int line, const std::string &label, const std::string &value, float width, float valueAt, bool selected, bool enabled)
    {
      const float unit = ImGui::GetFontSize(), height = RowHeight(), pad = unit * 0.6f;
      const ImVec2 p = ImGui::GetCursorScreenPos(), q(p.x + width, p.y + height);
      ImDrawList *draw = ImGui::GetWindowDrawList();
      if (selected)
        Themes::DrawSelected(draw, p, q);
      const float alpha = enabled ? 1.0f : 0.5f;
      const float y = p.y + (height - unit) * 0.5f;
      draw->AddText(ImVec2(p.x + pad, y), Themes::Get32(selected ? Themes::Colour::OnAccent : Themes::Colour::Text, alpha), label.c_str());
      draw->AddText(ImVec2(p.x + valueAt, y), Themes::Get32(selected ? Themes::Colour::OnAccent : Themes::Colour::Dim, alpha), value.c_str());
      ImGui::Dummy(ImVec2(width, height));
      s_boxes.push_back({ p.x, p.y, q.x, q.y, line });
    }

    void DrawTitle(const char *text)
    {
      ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.25f);
      ImGui::TextUnformatted(text);
      ImGui::PopFont();
      ImGui::Dummy(ImVec2(0.0f, ImGui::GetFontSize() * 0.1f));
    }

    void DrawRoot()
    {
      const float unit = ImGui::GetFontSize();
      const std::string slot = "< Slot " + std::to_string(s_slot) + " >";
      const float value = ImGui::CalcTextSize(slot.c_str()).x;
      const std::vector<Hint> hints = Hints();
      // As wide as with every hint, so that it does not change its size
      const float width = std::max({ ImGui::CalcTextSize("Exit to the game list").x + value + unit * 2.0f, HintsWidth(hints), unit * 17.0f });
      if (s_game)
      {
        // Which game this is, in two lines if need be
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.8f);
        ImGui::TextDisabled("%s", s_aim.linked ? "Paused  -  linked with the second cabinet" : "Paused");
        ImGui::PopFont();
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + width);
        DrawTitle(s_game->title.c_str());
        ImGui::PopTextWrapPos();
      }
      else
        DrawTitle("Paused");
      ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, unit * 0.12f));
      s_boxes.clear();
      for (int i = 0; i < int(s_items.size()); i++)
      {
        const Item &item = s_items[size_t(i)];
        const bool selected = i == s_selected, load = item.action == Action::LoadState;
        const bool empty = load && !s_hasSaveState && !s_aim.linked;
        std::string text;
        if (item.kind == Kind::State && !s_aim.linked)
          text = selected ? slot : "  Slot " + std::to_string(s_slot);
        DrawRow(i, empty ? std::string(item.label) + " (empty)" : item.label, text, width, width - value - unit * 0.6f, selected, ItemEnabled(i));
      }
      ImGui::PopStyleVar();
      ImGui::Dummy(ImVec2(0.0f, unit * 0.2f));
      DrawHints(hints);
    }

    void DrawPointers()
    {
      static const ImU32 colours[SwitchPads::kPlayers] = { IM_COL32(255, 64, 51, 255), IM_COL32(77, 255, 89, 255) };
      ImDrawList *draw = ImGui::GetForegroundDrawList();
      const float s = ImGui::GetIO().DisplaySize.y / 720.0f;
      for (int p = SwitchPads::kPlayers - 1; p >= 0; p--)
      {
        const Player &player = s_players[p];
        if (!player.pointer)
          continue;
        const ImVec2 at(player.x, player.y);
        if (SwitchAim::MouseInUse(p))
        {
          // An arrow, in two parts as it is not convex
          const ImVec2 tip = at, left(at.x, at.y + 26.0f * s), middle(at.x + 6.5f * s, at.y + 20.0f * s), right(at.x + 18.5f * s, at.y + 18.5f * s);
          draw->AddTriangleFilled(tip, left, middle, colours[p]);
          draw->AddTriangleFilled(tip, middle, right, colours[p]);
          const ImVec2 outline[] = { tip, right, middle, left };
          draw->AddPolyline(outline, 4, IM_COL32(255, 255, 255, 255), ImDrawFlags_Closed, 2.0f * s);
        }
        else
        {
          draw->AddCircle(at, 13.0f * s, IM_COL32(0, 0, 0, 255), 0, 7.0f * s);
          draw->AddCircle(at, 13.0f * s, colours[p], 0, 3.5f * s);
          draw->AddCircleFilled(at, 3.0f * s, IM_COL32(255, 255, 255, 255));
        }
      }
    }
    // The settings: a list that scrolls when it is long, the
    // values on the right, and what the chosen line is about below it
    void DrawSettings(const ImVec2 &screen)
    {
      const std::vector<GameSettings::Line> lines = SettingLines();
      const ImGuiStyle &style = ImGui::GetStyle();
      const float unit = ImGui::GetFontSize();
      const float gap = unit * 2.0f;
      const float arrow = ImGui::CalcTextSize("< ").x;
      const std::vector<Hint> hints = Hints();
      float labels = ImGui::CalcTextSize("Ask for controllers at the start").x;
      float values = ImGui::CalcTextSize("down to 75%").x;
      for (const GameSettings::Line &line : lines)
      {
        labels = std::max(labels, ImGui::CalcTextSize(line.label.c_str()).x);
        values = std::max(values, ImGui::CalcTextSize(line.value.c_str()).x);
      }
      const float width = std::min(std::max(labels + gap + values + arrow * 2.0f + unit * 1.2f, HintsWidth(hints)), screen.x - style.WindowPadding.x * 4.0f);

      DrawTitle(s_level == Level::Page ? GameSettings::PageName(s_page) : "Settings");

      // The title, the lines of text below and the space around them
      const float row = RowHeight() + unit * 0.05f, text = ImGui::GetTextLineHeightWithSpacing();
      const int count = int(lines.size());
      const int room = std::max(4, int((screen.y * 0.96f - style.WindowPadding.y * 2.0f - text * 6.4f) / row));
      const int shown = std::min(count, room);
      const int selected = std::clamp(s_selected, 0, std::max(0, count - 1));
      s_first = std::clamp(s_first, selected - shown + 1, selected);
      s_first = std::clamp(s_first, 0, count - shown);

      s_boxes.clear();
      const float left = ImGui::GetCursorPosX();
      ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, unit * 0.05f));
      const ImVec2 top = ImGui::GetCursorScreenPos();
      for (int i = s_first; i < s_first + shown; i++)
      {
        const GameSettings::Line &line = lines[size_t(i)];
        const bool change = i == selected && line.enabled && s_page != GameSettings::Buttons && !line.value.empty();
        DrawRow(i, line.label, line.value.empty() ? "" : change ? "< " + line.value + " >" : "  " + line.value, width,
                unit * 0.6f + labels + gap, i == selected, line.enabled);
      }
      if (count > shown)
      {
        // Which part of the list this is
        const float height = ImGui::GetCursorScreenPos().y - top.y, x = top.x + width + unit * 0.2f;
        ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(x, top.y + height * s_first / count), ImVec2(x + unit * 0.2f, top.y + height * (s_first + shown) / count),
                                                  Themes::Get32(Themes::Colour::Dim, 0.7f), unit * 0.1f);
      }
      ImGui::PopStyleVar();
      ImGui::Dummy(ImVec2(0.0f, unit * 0.1f));

      // Always two lines, so the list does not move
      const float textTop = ImGui::GetCursorPosY();
      std::string about = count ? lines[size_t(selected)].help : "";
      ImVec4 colour = Themes::Get(Themes::Colour::Text);
      if (s_listen == Listen::Release || s_listen == Listen::Press)
      {
        const int seconds = (kListenUpdates - (s_listen == Listen::Press ? s_listenUpdates : 0) + 59) / 60;
        about = std::string("Press the button for: ") + (s_context.game ? GameButtons::Label(*s_context.game, s_listenAction) : PadLayout::Info(s_listenAction).label) + "\nNothing changes if you wait " + std::to_string(seconds) + " s.";
        colour = Themes::Get(Themes::Colour::Warn);
      }
      else if (!s_note.empty())
      {
        about = s_note;
        colour = Themes::Get(Themes::Colour::Warn);
      }
      ImGui::PushTextWrapPos(left + width);
      ImGui::TextColored(colour, "%s", about.empty() ? " " : about.c_str());
      ImGui::PopTextWrapPos();
      ImGui::SetCursorPosY(std::max(ImGui::GetCursorPosY(), textTop + text * 2.0f));
      DrawHints(hints);
    }
#else
    PadState s_pad;
    bool s_padReady = false;

    void StartControls()
    {
      if (!s_padReady)
      {
        padInitializeDefault(&s_pad);
        s_padReady = true;
      }
      padUpdate(&s_pad);          // - and + are held now: not "pressed" on the next update
    }

    Controls ReadControls()
    {
      Controls c;
      padUpdate(&s_pad);
      const u64 down = padGetButtonsDown(&s_pad);
      c.down = (down & (HidNpadButton_Down | HidNpadButton_StickLDown) ? 1 : 0) - (down & (HidNpadButton_Up | HidNpadButton_StickLUp) ? 1 : 0);
      c.right = (down & (HidNpadButton_Right | HidNpadButton_StickLRight) ? 1 : 0) - (down & (HidNpadButton_Left | HidNpadButton_StickLLeft) ? 1 : 0);
      c.slot = down & HidNpadButton_R ? 1 : down & HidNpadButton_L ? -1 : 0;
      c.confirm = (down & HidNpadButton_A) != 0;
      c.back = (down & HidNpadButton_B) != 0;
      c.held = (padGetButtons(&s_pad) & kMenuButtons) != 0;
      return c;
    }

    std::string Help() { return "A: choose   B: back   L/R: slot"; }
    void DrawPointers() {}
#endif

    bool EnsureContext()
    {
      if (s_ctx)
        return true;
      ImGuiContext *previous = ImGui::GetCurrentContext();
      s_ctx = ImGui::CreateContext();
      ImGui::SetCurrentContext(s_ctx);
      ImGuiIO &io = ImGui::GetIO();
      io.IniFilename = nullptr;
#ifdef __SWITCH2__
      Themes::AddFont();
#else
      io.Fonts->AddFontDefaultVector();
#endif
      ImGui::StyleColorsDark();
      ImGuiStyle &style = ImGui::GetStyle();
      style.FontScaleMain = 1.6f;
      style.ScaleAllSizes(1.6f);
      style.WindowRounding = 8.0f;
      style.FrameRounding = 6.0f;
      const bool ok = ImGui_ImplOpenGL3_Init("#version 410");
      if (!ok)
      {
        ImGui::DestroyContext(s_ctx);
        s_ctx = nullptr;
      }
      ImGui::SetCurrentContext(previous);
      return ok;
    }

    bool ItemEnabled(int i)
    {
      const Action action = s_items[size_t(i)].action;
      if (s_aim.linked && (action == Action::SaveState || action == Action::LoadState))
        return false;
      return action != Action::LoadState || s_hasSaveState;
    }
  }

  void SetPlayer2(bool connected)
  {
    if (!s_open || connected == s_aim.player2)
      return;
    s_aim.player2 = connected;
    BuildItems();
    s_selected = std::min(s_selected, int(s_items.size()) - 1);
  }

#ifdef __SWITCH2__
  void UseSettings(Util::Config::Node *config, const GameSettings::Context &context, const Game *game)
  {
    s_game = game;
    s_config = config;
    s_context = context;
  }

  unsigned TakeEffects()
  {
    const unsigned effects = s_effects;
    s_effects = 0;
    return effects;
  }

  void OnlyTarget()
  {
    if (!StartTarget(Action::Cancel))
      s_pending = Action::Cancel;
  }

  void SetAimOptions(const AimOptions &aim)
  {
    if (!s_open)
      return;
    s_aim = aim;
    // Player 2's line may come or go on the first page of the menu
    BuildItems();
    if (s_level == Level::Root)
      s_selected = std::min(s_selected, int(s_items.size()) - 1);
  }
#endif

  void Open(bool hasSaveState, int slot, const AimOptions &aim)
  {
#ifdef __SWITCH2__
    s_level = Level::Root;
    s_controls = false;
    s_listen = Listen::No;
    s_gyro = Gyro::No;
    s_target = Target::No;
    s_note.clear();
    s_effects = 0;
#endif
    s_slot = slot;
    s_aim = aim;
    for (int &source : s_aim.source)
      source = source < 0 || source > 2 ? 0 : source;
    BuildItems();
    StartControls();
    s_boxes.clear();
    s_open = true;
    s_hasSaveState = hasSaveState;
    s_selected = 0;
    s_pending = Action::None;
  }

  bool IsOpen()
  {
    return s_open;
  }

  int CurrentSlot()
  {
    return s_slot;
  }

  void SetHasSaveState(bool hasSaveState)
  {
    s_hasSaveState = hasSaveState;
  }

  Action Update()
  {
    if (!s_open)
      return Action::None;

#ifdef __SWITCH2__
    if (s_listen != Listen::No)
      return UpdateListening();
    if (s_gyro != Gyro::No)
      return UpdateGyro();
    if (s_target != Target::No)
      return UpdateTarget();
#endif
    const Controls c = ReadControls();
#ifdef __SWITCH2__
    if (s_controls)
    {
      s_controls = !c.back && !c.confirm && c.clicked < 0;
      return Action::None;
    }
    if (s_level != Level::Root)
      return UpdateSettings(c);
#endif

    if (s_pending != Action::None)
    {
      if (c.held)
        return Action::None;
      const Action a = s_pending;
      s_pending = Action::None;
#ifdef __SWITCH2__
      if ((a == Action::Cancel || a == Action::SaveState || a == Action::LoadState) && StartTarget(a))
        return Action::None;
#endif
      s_open = a == Action::ChangeControllers;
      return a;
    }

    const int count = int(s_items.size());
    if (c.down)
      s_selected = ((s_selected + c.down) % count + count) % count;
    if (c.clicked >= 0 && c.clicked < count)
      s_selected = c.clicked;

    if (c.slot && !s_aim.linked)
    {
      s_slot = (s_slot + 10 + c.slot) % 10;
      return Action::SlotChanged;
    }

    const Item selected = s_items[size_t(s_selected)];
    const bool chosen = c.confirm || c.clicked >= 0;
#ifdef __SWITCH2__
    if (selected.kind == Kind::Settings)
    {
      if (chosen && s_config)
      {
        Enter(Level::Pages, 0);
        return Action::None;
      }
    }
    else if (selected.kind == Kind::Controls)
    {
      if (chosen)
      {
        s_controls = true;
        s_boxes.clear();
        return Action::None;
      }
    }
    else
#endif
    if ((selected.kind == Kind::Slot && chosen) || ((selected.kind == Kind::Slot || selected.kind == Kind::State) && c.right && !s_aim.linked))
    {
      s_slot = (s_slot + 10 + (c.right < 0 ? -1 : 1)) % 10;
      return Action::SlotChanged;
    }
    else if (chosen)
    {
      if (ItemEnabled(s_selected))
        s_pending = selected.action;
      else
        ShowMessage(s_aim.linked ? "No saved states while two cabinets are linked" : "No saved state for this game yet");
      return Action::None;
    }

    if (c.back)
      s_pending = Action::Cancel;
    return Action::None;
  }

  void ShowMessage(const char *text, int seconds)
  {
    s_message = text;
    s_messageEnd = SDL_GetPerformanceCounter() + seconds * SDL_GetPerformanceFrequency();
  }

  void Draw(int width, int height)
  {
    bool showMessage = !s_message.empty() && SDL_GetPerformanceCounter() < s_messageEnd;
    if (!showMessage)
      s_message.clear();
#ifdef __SWITCH2__
    showMessage &= !s_open || s_target == Target::No;      // the players' boxes are there
#endif
    if (!s_open && !showMessage)
      return;
    if (!EnsureContext())
      return;

    ImGuiContext *previous = ImGui::GetCurrentContext();
    ImGui::SetCurrentContext(s_ctx);
    ImGuiIO &io = ImGui::GetIO();
    io.DisplaySize = ImVec2(float(width), float(height));
    // As large on the screen at every resolution
    const float size = std::max(float(height) / 720.0f, 0.6f);
    ImGui::GetStyle().FontScaleMain = 1.6f * size;
#ifdef __SWITCH2__
    if (s_config)
      Themes::Update(*s_config, size, true);        // the colours of the settings menu
#endif
    io.DeltaTime = 1.0f / 60.0f;

    ImGui_ImplOpenGL3_NewFrame();
    ImGui::NewFrame();

    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
      ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
      ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoFocusOnAppearing;

#ifdef __SWITCH2__
    if (s_open && s_controls && s_config && s_game)
      ControlsScreen::DrawInMenu(*s_config, *s_game);
    else if (s_open && s_target != Target::No)
      DrawTarget(io.DisplaySize);
    else
#endif
    if (s_open)
    {
      ImGui::GetBackgroundDrawList()->AddRectFilled(ImVec2(0, 0), io.DisplaySize, IM_COL32(0, 0, 0, 140));

      ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
      ImGui::SetNextWindowBgAlpha(0.92f);
      ImGui::Begin("##ingamemenu", nullptr, flags);
#ifdef __SWITCH2__
      const bool calibrating = s_gyro == Gyro::Release || s_gyro == Gyro::Still || s_gyro == Gyro::Point;
      if (calibrating)
        DrawGyro();
      else if (s_level != Level::Root)
        DrawSettings(io.DisplaySize);
      else
        DrawRoot();
#else
      {
      ImGui::TextUnformatted("Paused");
      ImGui::Separator();
      const float itemWidth = ImGui::CalcTextSize("Exit to the game list").x + ImGui::GetStyle().FramePadding.x * 8;
      ImGui::Dummy(ImVec2(itemWidth, 0.0f));
      s_boxes.clear();
      for (int i = 0; i < int(s_items.size()); i++)
      {
        const bool enabled = ItemEnabled(i);
        if (!enabled)
          ImGui::BeginDisabled();
        const std::string label = enabled ? ItemText(s_items[size_t(i)]) : std::string("Load State (empty)");
        ImGui::Selectable(label.c_str(), i == s_selected);
        const ImVec2 p = ImGui::GetItemRectMin(), q = ImGui::GetItemRectMax();
        s_boxes.push_back({ p.x, p.y, q.x, q.y, i });
        if (!enabled)
          ImGui::EndDisabled();
      }
      ImGui::Separator();
      ImGui::TextDisabled("%s", Help().c_str());
      }
#endif
      ImGui::End();
#ifdef __SWITCH2__
      if (!calibrating)
#endif
      DrawPointers();
    }

    if (showMessage)
    {
      ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y - 40.0f), ImGuiCond_Always, ImVec2(0.5f, 1.0f));
      ImGui::SetNextWindowBgAlpha(0.85f);
      // Its size at once, and never wider than the screen
      const ImVec2 padding = ImGui::GetStyle().WindowPadding;
      const float widest = io.DisplaySize.x * 0.94f - padding.x * 2.0f;
      const ImVec2 text = ImGui::CalcTextSize(s_message.c_str(), nullptr, false, widest);
      ImGui::SetNextWindowSize(ImVec2(std::ceil(text.x) + padding.x * 2.0f + 1.0f, std::ceil(text.y) + padding.y * 2.0f + 1.0f));
      ImGui::Begin("##ingamemessage", nullptr, flags & ~ImGuiWindowFlags_AlwaysAutoResize);
      ImGui::PushTextWrapPos(padding.x + widest);
      ImGui::TextUnformatted(s_message.c_str());
      ImGui::PopTextWrapPos();
      ImGui::End();
    }

    ImGui::Render();

    GLint drawFbo = 0, viewport[4];
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFbo);
    glGetIntegerv(GL_VIEWPORT, viewport);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glViewport(0, 0, width, height);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, drawFbo);

    ImGui::SetCurrentContext(previous);
  }

  void Shutdown()
  {
    s_open = false;
    s_pending = Action::None;
    s_message.clear();
    if (!s_ctx)
      return;
    ImGuiContext *previous = ImGui::GetCurrentContext();
    ImGuiContext *ctx = s_ctx;
    s_ctx = nullptr;
    ImGui::SetCurrentContext(ctx);
    ImGui_ImplOpenGL3_Shutdown();
    ImGui::DestroyContext(ctx);
#ifdef __SWITCH2__
    Themes::CloseFont();
#endif
    ImGui::SetCurrentContext(previous == ctx ? nullptr : previous);
  }
}
