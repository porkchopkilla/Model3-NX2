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
 * MenuPads.cpp
 *
 * Model3NX2 (December 2026). See MenuPads.h.
 */

#ifdef __SWITCH2__

#include "MenuPads.h"
#include "AimConfig.h"
#include "SwitchAim.h"
#include "SwitchPads.h"
#include "Pkgs/imgui/imgui.h"
#include "Pkgs/imgui/imgui_impl_sdl2.h"
#include <algorithm>
#include <cfloat>
#include <cmath>

namespace MenuPads
{
  namespace
  {
    constexpr int kPlayers = SwitchPads::kPlayers;
    constexpr float kTakesOver = 45.0f;   // pixels the pointer must move after the stick was used

    State s_state;
    bool s_aiming = false;                // SwitchAim is set up for the pointer
    int s_sources[kPlayers] = {};
    bool s_live[kPlayers] = {};
    ImVec2 s_at[kPlayers], s_anchor[kPlayers];
    int s_active = 0;                     // whose pointer is the mouse
    bool s_mouseDown = false, s_keyDown = false;  // what the button is that is held

    bool Single(const SwitchPads::View &view)
    {
      return view.connected && !view.shared && view.hold != PadLayout::Pair;
    }

    void Release()
    {
      ImGuiIO &io = ImGui::GetIO();
      for (const ImGuiKey key : { ImGuiKey_LeftArrow, ImGuiKey_RightArrow, ImGuiKey_UpArrow, ImGuiKey_DownArrow, ImGuiKey_Space, ImGuiKey_Escape })
        io.AddKeyEvent(key, false);
      if (s_mouseDown)
        io.AddMouseButtonEvent(0, false);
      s_mouseDown = s_keyDown = false;
    }

    void UseStick()
    {
      if (s_state.pointing)
        ImGui::GetIO().AddMousePosEvent(-FLT_MAX, -FLT_MAX);
      s_state.pointing = false;
      for (int p = 0; p < kPlayers; p++)
        s_anchor[p] = s_at[p];
    }

    void UpdateAim(const Util::Config::Node &config, bool aim)
    {
      if (aim)
      {
        int sources[kPlayers];
        for (int p = 0; p < kPlayers; p++)
          sources[p] = Single(SwitchPads::Get(p)) ? SwitchAim::Gyro : SwitchAim::Stick;
        if (s_state.single && (!s_aiming || !std::equal(sources, sources + kPlayers, s_sources)))
        {
          SwitchAim::Settings settings = ReadAimSettings(config);
          std::copy(sources, sources + kPlayers, settings.source);
          std::copy(sources, sources + kPlayers, s_sources);
          SwitchAim::Configure(settings);
          s_aiming = true;
        }
        else if (!s_state.single && s_aiming)
          Stop();
        if (s_aiming)
          SwitchAim::Update();
      }
      else
        s_aiming = false;                 // set up again afterwards

      const ImVec2 size = ImGui::GetIO().DisplaySize;
      for (int p = 0; p < kPlayers; p++)
      {
        const SwitchPads::View &view = SwitchPads::Get(p);
        if (aim && Single(view) && (view.down & (PadLayout::StickL | PadLayout::StickR)))
          SwitchAim::Center(p);
        float x = 0.5f, y = 0.5f;
        const bool live = Single(view) && SwitchAim::Get(p, x, y);
        s_at[p] = ImVec2(x * size.x, y * size.y);
        if (live && !s_live[p])
          s_anchor[p] = s_at[p];
        s_live[p] = live;
      }
      if (!s_live[s_active] && s_state.pointing)
        UseStick();
    }
  }

  const State &Get()
  {
    return s_state;
  }

  void Update(const Util::Config::Node &config, bool aim, bool listening)
  {
    SwitchPads::Update();
    const bool was = s_state.single, pointing = s_state.pointing;
    s_state = State();
    s_state.pointing = pointing;
    for (int p = kPlayers - 1; p >= 0; p--)
    {
      if (Single(SwitchPads::Get(p)))
      {
        s_state.single = true;
        s_state.hold = SwitchPads::Get(p).hold;
      }
    }
    if (s_state.single != was)
    {
      ImGui_ImplSDL2_SetGamepadMode(s_state.single ? ImGui_ImplSDL2_GamepadMode_Manual : ImGui_ImplSDL2_GamepadMode_AutoFirst, nullptr, s_state.single ? 0 : -1);
      Release();
      UseStick();
    }
    UpdateAim(config, aim);
    if (!s_state.single)
      return;
    if (listening)
    {
      Release();
      return;
    }

    ImGuiIO &io = ImGui::GetIO();
    bool left = false, right = false, up = false, down = false, choose = false, back = false, trigger = false;
    for (int p = 0; p < kPlayers; p++)
    {
      using namespace PadLayout;
      const SwitchPads::View &view = SwitchPads::Get(p);
      if (!view.connected)
        continue;
      const bool side = std::fabs(view.stickX) > std::fabs(view.stickY);
      left |= side && view.stickX < -0.55f;
      right |= side && view.stickX > 0.55f;
      up |= !side && view.stickY > 0.55f;
      down |= !side && view.stickY < -0.55f;
      const bool leftOne = view.hold == LeftAlone;
      choose |= (view.held & (leftOne ? Right : A)) != 0;
      back |= (view.held & (leftOne ? Down : B)) != 0;
      s_state.back |= (view.down & (leftOne ? Down : B)) != 0;
      trigger |= s_live[p] && (view.held & (ZL | ZR));
      if (view.hold == Pair)
      {
        left |= (view.held & Left) != 0;
        right |= (view.held & Right) != 0;
        up |= (view.held & Up) != 0;
        down |= (view.held & Down) != 0;
      }
      s_state.settings |= (view.down & (leftOne ? Minus : Plus)) != 0;
      s_state.quit |= view.hold == Pair && (view.down & Minus);
      s_state.update |= !leftOne && (view.down & Y);
      s_state.check |= (view.down & R) != 0;
      s_state.tab += ((view.down & (R | LeftSR | RightSR)) ? 1 : 0) - ((view.down & (L | LeftSL | RightSL)) ? 1 : 0);
    }
    s_state.tab = std::clamp(s_state.tab, -1, 1);

    if (left || right || up || down)
      UseStick();
    else
    {
      for (int p = 0; p < kPlayers; p++)
      {
        const float x = s_at[p].x - s_anchor[p].x, y = s_at[p].y - s_anchor[p].y;
        if (!s_live[p] || (s_state.pointing && s_active == p) || x * x + y * y < kTakesOver * kTakesOver)
          continue;
        s_state.pointing = true;
        s_active = p;
        for (int other = 0; other < kPlayers; other++)
          s_anchor[other] = s_at[other];
      }
    }
    if (s_state.pointing)
      io.AddMousePosEvent(s_at[s_active].x, s_at[s_active].y);

    io.AddKeyEvent(ImGuiKey_LeftArrow, left);
    io.AddKeyEvent(ImGuiKey_RightArrow, right);
    io.AddKeyEvent(ImGuiKey_UpArrow, up);
    io.AddKeyEvent(ImGuiKey_DownArrow, down);
    io.AddKeyEvent(ImGuiKey_Escape, back);

    // Choosing is a click where the pointer is, or what the cursor is on. It
    // stays what it was until the button is released.
    if (!s_mouseDown && !s_keyDown)
    {
      s_mouseDown = s_state.pointing && (choose || trigger);
      s_keyDown = !s_state.pointing && choose;
      if (s_mouseDown)
        io.AddMouseButtonEvent(0, true);
      if (s_keyDown)
        io.AddKeyEvent(ImGuiKey_Space, true);
    }
    else if (!choose && !trigger)
    {
      if (s_mouseDown)
        io.AddMouseButtonEvent(0, false);
      if (s_keyDown)
        io.AddKeyEvent(ImGuiKey_Space, false);
      s_mouseDown = s_keyDown = false;
    }
  }

  void ScrollAtEdges()
  {
    if (!s_state.pointing || ImGui::GetScrollMaxY() <= 0.0f)
      return;
    const ImVec2 p = ImGui::GetWindowPos(), size = ImGui::GetWindowSize(), at = s_at[s_active];
    const float zone = 48.0f;
    if (at.x < p.x || at.x > p.x + size.x || at.y < p.y || at.y > p.y + size.y || !ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows))
      return;
    const float above = (p.y + zone - at.y) / zone, below = (at.y - (p.y + size.y - zone)) / zone;
    const float speed = below > 0.0f ? below : above > 0.0f ? -above : 0.0f;
    if (speed != 0.0f)
      ImGui::SetScrollY(std::clamp(ImGui::GetScrollY() + speed * 700.0f * std::min(ImGui::GetIO().DeltaTime, 0.05f), 0.0f, ImGui::GetScrollMaxY()));
  }

  void DrawPointers()
  {
    static const ImU32 colours[kPlayers] = { IM_COL32(255, 64, 51, 255), IM_COL32(77, 255, 89, 255) };
    ImDrawList *draw = ImGui::GetForegroundDrawList();
    for (int p = kPlayers - 1; p >= 0; p--)
    {
      if (!s_live[p])
        continue;
      // Faint while the stick is used
      const int alpha = s_state.pointing && s_active == p ? 255 : 90;
      const ImU32 mask = (ImU32(alpha) << IM_COL32_A_SHIFT) | ~IM_COL32_A_MASK;
      draw->AddCircle(s_at[p], 13.0f, IM_COL32(0, 0, 0, 255) & mask, 0, 7.0f);
      draw->AddCircle(s_at[p], 13.0f, colours[p] & mask, 0, 3.5f);
      draw->AddCircleFilled(s_at[p], 3.0f, IM_COL32(255, 255, 255, 255) & mask);
    }
  }

  void Stop()
  {
    if (s_aiming)
      SwitchAim::Stop();
    s_aiming = false;
    s_state.pointing = false;
    for (bool &live : s_live)
      live = false;
  }
}

#endif // __SWITCH2__
