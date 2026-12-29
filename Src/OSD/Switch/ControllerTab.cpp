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
 * ControllerTab.cpp
 *
 * Model3NX2 (December 2026): the Controller tab of the settings. The settings
 * are created with the others in DefaultConfig() (Main.cpp).
 */

#include "ControllerTab.h"
#include "GamePresets.h"
#include "MenuPads.h"
#include "Rows.h"
#include "Pkgs/imgui/imgui.h"
#include <algorithm>

namespace ControllerTab
{
  namespace
  {
    const char *const kSources[] = { "Stick", "Gyro", "Joy-Con mouse" };

    // Node::SetValue() can replace the value and drop its range: keep it
    template <typename T>
    void Store(Util::Config::Node &config, const char *key, const T &value)
    {
      Util::Config::Node &node = config.Get(key);
      const auto range = node.GetValue() ? node.GetValue()->GetValueRange() : nullptr;
      node.SetValue(value);
      if (range)
        node.GetValue()->SetValueRange(range);
    }

    bool SourceCombo(Util::Config::Node &config, const char *label, const char *key)
    {
      int source = config[key].ValueAsDefault<int>(0);
      if (source < 0 || source > 2)
        source = 0;
      if (!Rows::Choice(label, &source, kSources, 3))
        return false;
      Store(config, key, source);
      return true;
    }

    bool Percent(Util::Config::Node &config, const char *label, const char *key, int low, int high)
    {
      int value = config[key].ValueAsDefault<int>(100);
      if (!Rows::Slider(label, &value, low, high, "%d%%"))
        return false;
      Store(config, key, value);
      return true;
    }

    bool Check(Util::Config::Node &config, const char *label, const char *key, const char *about = nullptr)
    {
      bool value = config[key].ValueAsDefault<bool>(false);
      if (!Rows::Switch(label, &value, about))
        return false;
      Store(config, key, value);
      return true;
    }

    void TestBox(const AimTest (&test)[2], ImVec2 box)
    {
      static const ImU32 colours[2] = { IM_COL32(255, 64, 51, 255), IM_COL32(77, 255, 89, 255) };
      const ImVec2 p = ImGui::GetCursorScreenPos();
      ImDrawList *draw = ImGui::GetWindowDrawList();
      const ImVec2 q(p.x + box.x, p.y + box.y);
      draw->AddRectFilled(p, q, IM_COL32(18, 20, 28, 255), 6.0f);
      draw->AddLine(ImVec2(p.x + box.x * 0.5f, p.y), ImVec2(p.x + box.x * 0.5f, q.y), IM_COL32(60, 64, 80, 255));
      draw->AddLine(ImVec2(p.x, p.y + box.y * 0.5f), ImVec2(q.x, p.y + box.y * 0.5f), IM_COL32(60, 64, 80, 255));
      draw->AddRect(p, q, IM_COL32(110, 116, 140, 255), 6.0f);
      draw->PushClipRect(p, q, true);
      for (int i = 1; i >= 0; i--)
      {
        if (!test[i].connected)
          continue;
        const ImVec2 c(p.x + test[i].x * box.x, p.y + test[i].y * box.y);
        const float r = 9.0f;
        draw->AddCircle(c, r, IM_COL32(0, 0, 0, 255), 0, 6.0f);
        draw->AddCircle(c, r, colours[i], 0, 3.0f);
      }
      draw->PopClipRect();
      ImGui::Dummy(box);
    }
  }

  bool Draw(Util::Config::Node &config, const AimTest (&test)[2], Calibration &calibration)
  {
    bool changed = false;
    const float spacing = ImGui::GetStyle().ItemSpacing.x * 1.5f;
    const float left = ImGui::GetContentRegionAvail().x * 0.60f;

    ImGui::BeginChild("ControllerOptions", ImVec2(left, 0.0f), ImGuiChildFlags_NavFlattened);
    MenuPads::ScrollAtEdges();

    Rows::Heading("Aiming in gun games");
    changed |= SourceCombo(config, "Player 1", GamePresets::AimKey(config, 0));
    changed |= SourceCombo(config, "Player 2", GamePresets::AimKey(config, 1));
    changed |= Percent(config, "Gyro sensitivity", "GyroSensitivity", 25, 400);
    changed |= Percent(config, "Gyro sensitivity, handheld", "GyroSensitivityHandheld", 25, 400);
    changed |= Percent(config, "Mouse sensitivity", "MouseSensitivity", 25, 400);
    changed |= Check(config, "Reverse gyro left/right", "GyroInvertX");
    changed |= Check(config, "Reverse gyro up/down", "GyroInvertY");
    ImGui::BeginDisabled(!calibration.possible && !calibration.running);
    if (Rows::Press(calibration.running ? "Stop calibrating###Calibrate" : "Calibrate the gyro###Calibrate"))
      (calibration.running ? calibration.stop : calibration.start) = true;
    ImGui::EndDisabled();

    Rows::Heading("Racing games");
    {
      static const char *const kStrengths[] = { "Off", "Light", "Normal", "Strong" };
      int strength = std::clamp(config["Rumble"].ValueAsDefault<int>(2), 0, 3);
      if (Rows::Choice("Rumble", &strength, kStrengths, 4, "The force feedback of the arcade's steering wheel: contact, crashes, rough ground."))
        Store(config, "Rumble", strength);
    }

    Rows::Heading("When a game starts");
    if (Check(config, "Best controls for each game", "ControlPresets",
              "Gun games are aimed as set above, with the gyro at first. All other games use the stick."))
    {
      changed = true;
      if (!GamePresets::Controls(config))
        GamePresets::KeepAim(config);
    }
    Check(config, "Ask for controllers", "AskControllers");
    Check(config, "Show the controls while it loads", "ControlsScreen");
    Check(config, "Target to line up the aim", "AimTarget", "At the start and after a pause.");
    Check(config, "Set up cabinets and guns for me", "CabinetSetup");

    Rows::Heading("Game list");
    Check(config, "(-) quits", "MinusQuits");

    ImGui::EndChild();

    ImGui::SameLine(0.0f, spacing);
    ImGui::BeginChild("ControllerTest", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None, ImGuiWindowFlags_NoNav);
    Rows::Heading("Try it");
    const float width = ImGui::GetContentRegionAvail().x;
    TestBox(test, ImVec2(width, width * 0.56f));
    for (int i = 0; i < 2; i++)
      ImGui::TextDisabled("P%d: %s", i + 1, test[i].status);
    ImGui::Spacing();
    if (calibration.running)
    {
      if (calibration.joyCon)
        ImGui::TextWrapped("Lay the Joy-Con flat on a hard table with ZL or ZR towards the screen, and let go for five seconds. On something soft it takes a little longer.");
      else
        ImGui::TextWrapped("Put the %s on a hard table and let go of it. It has to lie still for five seconds.", calibration.handheld ? "console" : "controller");
      for (int i = 0; i < 2; i++)
      {
        if (calibration.progress[i] >= 0.0f)
          ImGui::ProgressBar(calibration.progress[i], ImVec2(width, 0.0f), calibration.progress[i] >= 1.0f ? "done" : calibration.progress[i] > 0.1f ? "still..." : "moving");
      }
      ImGui::EndChild();
      return changed;
    }
    if (!calibration.result.empty())
      ImGui::TextWrapped("%s", calibration.result.c_str());
    ImGui::TextWrapped("Mouse: slide a loose Joy-Con 2 on its edge.");
    ImGui::TextWrapped("Two players on one pair, and the buttons: see the Buttons tab.");
    ImGui::EndChild();
    return changed;
  }
}
