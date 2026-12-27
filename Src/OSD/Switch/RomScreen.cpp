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
 * RomScreen.cpp
 *
 * Model3NX2 (December 2026). See RomScreen.h.
 */

#ifdef __SWITCH2__

#include "RomScreen.h"
#include "GameLoader.h"
#include "ROMSet.h"
#include "Pkgs/imgui/imgui.h"
#include "Themes.h"
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <mutex>
#include <thread>

namespace RomScreen
{
  namespace
  {
    const char *const kWindow = "Check the games on the SD card";
    const char *const kFile = "Log/roms.txt";

    struct Line { std::string zip, text; bool good; };

    std::mutex s_mutex;                   // the lines and the present file
    std::vector<Line> s_lines;
    std::string s_now;
    std::thread s_thread;
    std::atomic<bool> s_stop{ false }, s_done{ false };
    size_t s_count = 0;
    bool s_open = false;

    void Check(std::string xmlFile, std::vector<std::string> zips)
    {
      FILE *f = fopen(kFile, "wb");
      GameLoader loader(xmlFile);
      for (const std::string &zip : zips)
      {
        if (s_stop)
          break;
        {
          std::lock_guard<std::mutex> lock(s_mutex);
          s_now = zip;
        }
        Line line{ zip, "", false };
        try
        {
          Game game;
          ROMSet roms;
          line.good = !loader.Load(&game, &roms, zip);
          line.text = line.good ? "fine" : loader.GetProblem();
          if (!line.good && line.text.empty())
            line.text = "Not a complete ROM set of a game that is supported.";
        }
        catch (const std::exception &e)
        {
          line.text = std::string("Could not be checked: ") + e.what();
        }
        if (f)
        {
          fprintf(f, "%s: %s\n%s", zip.c_str(), line.text.c_str(), line.good ? "" : "\n");
          for (const std::string &details : loader.GetDetails())
            fprintf(f, "    %s\n", details.c_str());
          fflush(f);
        }
        std::lock_guard<std::mutex> lock(s_mutex);
        // What is wrong first, the good ones after it
        const auto at = line.good ? s_lines.end() : std::find_if(s_lines.begin(), s_lines.end(), [](const Line &l) { return l.good; });
        s_lines.insert(at, line);
      }
      if (f)
        fclose(f);
      s_done = true;
    }
  }

  void Stop()
  {
    s_stop = true;
    if (s_thread.joinable())
      s_thread.join();
    s_stop = false;
  }

  void Open(const std::string &xmlFile, const std::vector<std::string> &zips)
  {
    if (s_open)
      return;
    Stop();
    s_lines.clear();
    s_now.clear();
    s_done = false;
    s_count = zips.size();
    s_open = true;
    s_thread = std::thread(Check, xmlFile, zips);
  }

  void Draw()
  {
    if (!s_open)
      return;
    if (!ImGui::IsPopupOpen(kWindow))
      ImGui::OpenPopup(kWindow);
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    const ImVec2 size(std::min(screen.x * 0.92f, 1400.0f), screen.y * 0.86f);
    ImGui::SetNextWindowPos(ImVec2(screen.x * 0.5f, screen.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(size);
    if (!ImGui::BeginPopupModal(kWindow, nullptr, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize))
      return;

    const bool done = s_done;
    {
      std::lock_guard<std::mutex> lock(s_mutex);
      const size_t bad = size_t(std::count_if(s_lines.begin(), s_lines.end(), [](const Line &l) { return !l.good; }));
      if (done)
        ImGui::Text("%zu checked: %zu fine, %zu with a problem. Also in Log/roms.txt.", s_lines.size(), s_lines.size() - bad, bad);
      else
        ImGui::Text("%zu of %zu: reading %s ...", s_lines.size() + 1, s_count, s_now.c_str());
      ImGui::Separator();
      const float foot = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y * 2.0f;
      ImGui::BeginChild("lines", ImVec2(0.0f, -foot), ImGuiChildFlags_NavFlattened);
      int id = 0;
      for (const Line &line : s_lines)
      {
        ImGui::PushID(id++);
        ImGui::PushStyleColor(ImGuiCol_Text, Themes::Get(line.good ? Themes::Colour::Good : Themes::Colour::Bad));
        ImGui::Selectable(line.good ? (line.zip + ": fine").c_str() : line.zip.c_str());      // something for the cursor to stand on
        ImGui::PopStyleColor();
        if (!line.good)
        {
          ImGui::Indent();
          ImGui::TextWrapped("%s", line.text.c_str());
          ImGui::Unindent();
        }
        ImGui::PopID();
      }
      ImGui::EndChild();
    }
    ImGui::Separator();
    if (ImGui::Button(done ? "Close###end" : "Stop###end", ImVec2(size.x * 0.25f, 0.0f)))
    {
      s_open = false;
      Stop();
      ImGui::CloseCurrentPopup();
    }
    if (ImGui::IsWindowAppearing())
    {
      ImGui::SetNavCursorVisible(true);
      ImGui::SetItemDefaultFocus();
    }
    ImGui::EndPopup();
  }
}

#endif // __SWITCH2__
