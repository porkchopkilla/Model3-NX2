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
 * UpdateScreen.cpp
 *
 * Model3NX2 (December 2026). See UpdateScreen.h.
 */

#ifdef __SWITCH2__

#include "UpdateScreen.h"
#include "SwitchPlatform.h"
#include "Updater.h"
#include "Rows.h"
#include "Pkgs/imgui/imgui.h"
#include <algorithm>

namespace UpdateScreen
{
  namespace
  {
    const char *const kWindow = "Model3NX2 update";
    bool s_open = false;            // at the next Draw()
    bool s_byItself = false;        // the player did not ask for the window
    bool s_offered = false;

    // The first lines of the release notes, without GitHub's formatting marks
    std::string ShortNotes(const std::string &notes)
    {
      std::string text;
      int lines = 0;
      bool lineStart = true;
      for (char c : notes)
      {
        if (lineStart && (c == '#' || c == ' '))
          continue;
        if (c == '*' && !lineStart)
          continue;
        if (c == '\n')
        {
          if (lineStart)
            continue;
          if (++lines == 8)
            break;
        }
        text += lineStart && c == '*' ? '-' : c;
        lineStart = c == '\n';
        if (text.size() > 600)
          break;
      }
      while (!text.empty() && (text.back() == '\n' || (text.back() & 0x80)))   // not half a character either
        text.pop_back();
      return text;
    }

    // A message of the updater as a sentence
    std::string Sentence(std::string text)
    {
      if (!text.empty() && text[0] >= 'a' && text[0] <= 'z')
        text[0] = char(text[0] - 32);
      if (!text.empty() && text.back() != '?' && text.back() != '.')
        text += '.';
      return text;
    }
  }

  void Start(const Util::Config::Node &config)
  {
    if (config["CheckForUpdates"].ValueAsDefault<bool>(true))
      Updater::Check(true);
  }

  std::string Hint()
  {
    const Updater::Status status = Updater::Get();
    switch (status.state)
    {
    case Updater::State::Available: return "(Y) Update to " + status.version;
    case Updater::State::Installed: return "(Y) Restart to use " + status.version;
    default: return "";
    }
  }

  void Open()
  {
    s_open = true;
    s_byItself = false;
  }

  bool Draw(Util::Config::Node &config, bool inGameList)
  {
    const Updater::Status status = Updater::Get();
    if (status.state == Updater::State::Available && !s_offered && inGameList && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId))
    {
      s_offered = true;
      if (config["UpdateLater"].ValueAsDefault<std::string>("none") != status.version)
        s_open = s_byItself = true;
    }
    if (s_open)
      ImGui::OpenPopup(kWindow);
    s_open = false;

    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    const float width = std::min(screen.x * 0.9f, 900.0f);
    ImGui::SetNextWindowPos(ImVec2(screen.x * 0.5f, screen.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(width, 0.0f));
    if (!ImGui::BeginPopupModal(kWindow, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove))
      return false;

    bool restart = false;
    // Puts the cursor on the button drawn last, when the buttons are new
    static Updater::State shown = Updater::State::Idle;
    const bool changed = shown != status.state;
    shown = status.state;
    auto cursorHere = [changed] {
      // A does nothing while the cursor is hidden, as it is until the first move
      if (ImGui::IsWindowAppearing() || changed)
        ImGui::SetNavCursorVisible(true);
      if (ImGui::IsWindowAppearing())
        ImGui::SetItemDefaultFocus();
      else if (changed)
        ImGui::SetKeyboardFocusHere(-1);
    };
    const ImVec2 button(width * 0.32f, 0.0f);

    switch (status.state)
    {
    case Updater::State::Available:
    {
      ImGui::Text("Version %s is available. This is version %s.", status.version.c_str(), SWITCH_APP_VERSION);
      const std::string notes = ShortNotes(status.notes);
      if (!notes.empty())
      {
        ImGui::Spacing();
        ImGui::TextWrapped("%s", notes.c_str());
      }
      ImGui::Separator();
      if (ImGui::Button("Update now", button))
        Updater::Download();
      if (!s_byItself)
        cursorHere();
      ImGui::SameLine();
      if (ImGui::Button("Later", button))
      {
        config.Get("UpdateLater").SetValue(status.version);     // do not offer this one again
        ImGui::CloseCurrentPopup();
      }
      // The window can come up just as a game is chosen: A must not start it
      if (s_byItself)
        cursorHere();
      break;
    }
    case Updater::State::Downloading:
    {
      ImGui::Text("Downloading version %s...", status.version.c_str());
      char text[64];
      snprintf(text, sizeof(text), "%.1f of %.1f MB", double(status.done) / 1e6, double(status.total) / 1e6);
      ImGui::ProgressBar(status.total ? float(double(status.done) / double(status.total)) : 0.0f, ImVec2(-1.0f, 0.0f), text);
      ImGui::Separator();
      if (ImGui::Button("Cancel", button))
        Updater::Cancel();
      cursorHere();
      break;
    }
    case Updater::State::Ready:
      ImGui::TextUnformatted("Installing...");
      Updater::Install();
      break;
    case Updater::State::Installed:
      ImGui::TextWrapped("Version %s is installed. It is used the next time Model3NX2 starts.", status.version.c_str());
      ImGui::Separator();
      if (ImGui::Button("Restart now", button))
      {
        restart = true;
        ImGui::CloseCurrentPopup();
      }
      cursorHere();
      ImGui::SameLine();
      if (ImGui::Button("Later", button))
        ImGui::CloseCurrentPopup();
      break;
    case Updater::State::Failed:
      ImGui::TextUnformatted("The update did not work.");
      ImGui::TextWrapped("%s", Sentence(status.message).c_str());
      ImGui::TextWrapped("Version %s stays as it is.", SWITCH_APP_VERSION);
      ImGui::Separator();
      if (ImGui::Button("Try again", button))
        Updater::Check(false);
      ImGui::SameLine();
      if (ImGui::Button("Close", button))
        ImGui::CloseCurrentPopup();
      cursorHere();
      break;
    default:        // checking again, or nothing newer
      ImGui::TextUnformatted(status.state == Updater::State::Checking ? "Checking..." : Sentence(status.message).c_str());
      ImGui::Separator();
      if (ImGui::Button("Close", button))
      {
        Updater::Cancel();
        ImGui::CloseCurrentPopup();
      }
      cursorHere();
      break;
    }
    ImGui::EndPopup();
    return restart;
  }

  void DrawSettings(Util::Config::Node &config)
  {
    const Updater::Status status = Updater::Get();
    bool automatic = config["CheckForUpdates"].ValueAsDefault<bool>(true);
    if (Rows::Switch("Look for a new version when the list opens", &automatic))
      config.Get("CheckForUpdates").SetValue(automatic);

    const bool available = status.state == Updater::State::Available || status.state == Updater::State::Installed;
    std::string text = "This is version " SWITCH_APP_VERSION ".";
    if (status.state == Updater::State::Checking)
      text = "Checking...";
    else if (!status.message.empty())
      text = Sentence(status.message);
    ImGui::BeginDisabled(Updater::Busy());
    if (Rows::Press(available ? "Show the update###Update" : "Check for updates now###Update", "", text.c_str()))
    {
      if (available)
        Open();
      else
        Updater::Check(false);
    }
    ImGui::EndDisabled();
  }
}

#endif // __SWITCH2__
