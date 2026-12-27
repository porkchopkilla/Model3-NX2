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
 * ButtonsTab.cpp
 *
 * Model3NX2 (December 2026): the Buttons tab of the settings. The settings are
 * created in GameButtons.cpp and the presets are in PadLayout.h.
 */

#include "ButtonsTab.h"
#include "GameButtons.h"
#include "Pkgs/imgui/imgui.h"
#include "Rows.h"
#include "Themes.h"

using namespace PadLayout;

namespace ButtonsTab
{
  namespace
  {
    constexpr double kSecondsToChoose = 6.0;

    int s_group = Shooting;
    int s_hold = Pair;
    std::string s_note;

    // Choosing a button
    enum class Step { None, WaitForRelease, Listen, Done } s_step = Step::None;
    int s_action = 0;
    uint64_t s_old = 0;           // what the cell had
    double s_deadline = 0.0;

    // Node::SetValue() can replace the value and drop its range: keep it
    template <typename T>
    void Store(Util::Config::Node &config, const std::string &key, const T &value)
    {
      Util::Config::Node &node = config.Get(key);
      const auto range = node.GetValue() ? node.GetValue()->GetValueRange() : nullptr;
      node.SetValue(value);
      if (range)
        node.GetValue()->SetValueRange(range);
    }

    uint64_t Load(const Util::Config::Node &config, int action)
    {
      return FromText(config[Key(Group(s_group), Hold(s_hold), action)].ValueAsDefault<std::string>("NONE"));
    }

    void Save(Util::Config::Node &config, int action, uint64_t buttons)
    {
      Store(config, Key(Group(s_group), Hold(s_hold), action), ToText(buttons));
    }

    // No game has all of these, so they can be on the same button
    bool OnlyInSomeGames(int action)
    {
      return s_group == Driving && action >= View1 && action <= Music;
    }

    void Assign(Util::Config::Node &config, uint64_t button)
    {
      s_note.clear();
      if (button == s_old)        // the same one again takes it off
      {
        Save(config, s_action, Load(config, s_action) & ~button);
        return;
      }
      Save(config, s_action, (Load(config, s_action) & ~s_old) | button);
      for (int a = 0; a < ActionCount; a++)
      {
        if (a == s_action || !Used(Group(s_group), a) || (OnlyInSomeGames(a) && OnlyInSomeGames(s_action)))
          continue;
        const uint64_t other = Load(config, a);
        if (other & button)
        {
          Save(config, a, other & ~button);
          s_note += (s_note.empty() ? "" : "\n") + ToText(button, true) + " no longer does: " + Info(a).label;
        }
      }
    }

    // Returns true when a button was assigned
    bool ChooseButton(Util::Config::Node &config, uint64_t held)
    {
      if (s_step == Step::None)
        return false;
      if (!ImGui::IsPopupOpen("Choose a button"))
        ImGui::OpenPopup("Choose a button");
      ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
      if (!ImGui::BeginPopupModal("Choose a button", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove))
        return false;

      bool assigned = false;
      const uint64_t usable = held & Buttons(Hold(s_hold));
      switch (s_step)
      {
      case Step::WaitForRelease:      // the A that opened this
        if (!held)
        {
          s_step = Step::Listen;
          s_deadline = ImGui::GetTime() + kSecondsToChoose;
        }
        break;
      case Step::Listen:
        if (const uint64_t button = FirstButton(usable))
        {
          Assign(config, button);
          assigned = true;
          s_step = Step::Done;
        }
        else if (ImGui::GetTime() > s_deadline)
          s_step = Step::Done;
        break;
      case Step::Done:                // the menu must not see the button
        if (!held)
          s_step = Step::None;
        break;
      default:
        break;
      }

      static const char *const from[] = { "", " on the left Joy-Con", " on the right Joy-Con" };
      ImGui::Text("Press a button%s for:", from[s_hold]);
      ImGui::TextUnformatted(Info(s_action).label);
      ImGui::Separator();
      if (s_old)
        ImGui::TextDisabled("Press %s again to take it off.", ToText(s_old, true).c_str());
      const double left = s_step == Step::Listen ? s_deadline - ImGui::GetTime() : kSecondsToChoose;
      ImGui::TextDisabled("Nothing changes if you wait %d s.", int(left) + 1);
      if (s_step == Step::None)
        ImGui::CloseCurrentPopup();
      ImGui::EndPopup();
      return assigned;
    }

    bool CanSplit()
    {
      return s_group == Driving || ForTwo(Group(s_group));
    }

    // Shows the buttons player 1 uses with the current settings
    void ShowUsedHold(const Util::Config::Node &config)
    {
      const bool split = CanSplit() && config[GameButtons::SplitKey(Group(s_group))].ValueAsDefault<bool>(false);
      s_hold = !split ? Pair : config["SplitPlayer1Left"].ValueAsDefault<bool>(false) ? LeftAlone : RightAlone;
      s_note.clear();
    }

    void Cell(int action, int column, uint64_t buttons)
    {
      ImGui::PushID(action * 2 + column);
      const std::string text = buttons ? ToText(buttons, true) : std::string();
      if (ImGui::Button((text + "##cell").c_str(), ImVec2(-1.0f, 0.0f)) && s_step == Step::None)
      {
        s_step = Step::WaitForRelease;
        s_action = action;
        s_old = buttons;
      }
      ImGui::PopID();
    }
  }

  Group ShownGroup()
  {
    return Group(s_group);
  }

  bool Choosing()
  {
    return s_step != Step::None;
  }

  bool Draw(Util::Config::Node &config, uint64_t held, const std::string (&players)[2])
  {
    static bool first = true;
    if (first)
      ShowUsedHold(config);
    first = false;

    bool changed = false;
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    const float left = ImGui::GetContentRegionAvail().x * 0.36f;

    ImGui::BeginChild("ButtonsOptions", ImVec2(left, 0.0f), ImGuiChildFlags_NavFlattened);
    Rows::Heading("Games");
    const char *groups[GroupCount];
    for (int g = 0; g < GroupCount; g++)
      groups[g] = GroupName(g);
    if (Rows::Choice("##group", &s_group, groups, GroupCount))
    {
      ShowUsedHold(config);
      changed = true;
    }

    if (CanSplit())
    {
    Rows::Heading("Joy-Cons");
    const char *const splitKey = GameButtons::SplitKey(Group(s_group));
    int split = config[splitKey].ValueAsDefault<bool>(false) ? 1 : 0;
    static const char *const splitNames[2][2] = { { "Pair: one player", "Split: one player each" }, { "Pair", "Only one of them" } };
    if (Rows::Choice("##split", &split, splitNames[s_group == Driving], 2))
    {
      Store(config, splitKey, split == 1);
      ShowUsedHold(config);
      changed = true;
    }
    if (split)
    {
      int side = config["SplitPlayer1Left"].ValueAsDefault<bool>(false) ? 1 : 0;
      static const char *const sides[] = { "Player 1: right one", "Player 1: left one" };
      if (Rows::Choice("##side", &side, sides, 2))
      {
        Store(config, "SplitPlayer1Left", side == 1);
        ShowUsedHold(config);
        changed = true;
      }
    }
    }
    if (s_group == Driving)
    {
      bool sideways = config["SidewaysDriving"].ValueAsDefault<bool>(true);
      if (Rows::Switch("One is held sideways", &sideways))
      {
        Store(config, "SidewaysDriving", sideways);
        changed = true;
      }
    }

    Rows::Heading("Try it");
    ImGui::Indent(Rows::Indent());
    for (int i = 0; i < 2; i++)
      ImGui::TextWrapped("P%d: %s", i + 1, players[i].c_str());
    if (!s_note.empty())
    {
      ImGui::Spacing();
      ImGui::PushStyleColor(ImGuiCol_Text, Themes::Get(Themes::Colour::Warn));
      ImGui::TextWrapped("%s", s_note.c_str());
      ImGui::PopStyleColor();
    }
    ImGui::Unindent(Rows::Indent());
    ImGui::EndChild();

    ImGui::SameLine(0.0f, spacing);
    ImGui::BeginChild("ButtonsTable", ImVec2(0.0f, 0.0f), ImGuiChildFlags_NavFlattened);
    Rows::Heading("Buttons");
    static const char *const holds[] = { "Pair or Pro Controller", "Left Joy-Con alone", "Right Joy-Con alone" };
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.55f);
    if (ImGui::Combo("##hold", &s_hold, holds, HoldCount))
      s_note.clear();
    ImGui::SameLine();
    if (ImGui::Button("Use the preset", ImVec2(-1.0f, 0.0f)))
    {
      for (int a = 0; a < ActionCount; a++)
      {
        if (Used(Group(s_group), a))
          Save(config, a, Preset(Group(s_group), Hold(s_hold), a));
      }
      s_note.clear();
      changed = true;
    }

    if (ImGui::BeginTable("buttons", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp))
    {
      ImGui::TableSetupColumn("", 0, 1.2f);
      ImGui::TableSetupColumn("", 0, 1.0f);
      ImGui::TableSetupColumn("", 0, 1.0f);
      for (int a = 0; a < ActionCount; a++)
      {
        if (!Used(Group(s_group), a))
          continue;
        const uint64_t buttons = Load(config, a);
        const uint64_t first = FirstButton(buttons);
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::AlignTextToFramePadding();
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + Rows::Indent());
        ImGui::TextUnformatted(Info(a).label);
        ImGui::TableNextColumn();
        Cell(a, 0, first);
        ImGui::TableNextColumn();
        Cell(a, 1, buttons & ~first);
      }
      ImGui::EndTable();
    }
    ImGui::EndChild();

    changed |= ChooseButton(config, held);
    return changed;
  }
}
