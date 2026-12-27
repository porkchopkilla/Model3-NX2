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
 * Notice.cpp
 *
 * Model3NX2 (December 2026). See Notice.h.
 */

#ifdef __SWITCH2__

#include "Notice.h"
#include "Pkgs/imgui/imgui.h"
#include <algorithm>
#include <cstdio>

namespace Notice
{
  namespace
  {
    const char *const kFile = "Log/notice.txt";     // relative, like ROMs/
    const char *const kWindow = "About the last game";
    std::string s_text;
  }

  const char *File()
  {
    return kFile;
  }

  void Leave(const std::string &text)
  {
    if (FILE *f = fopen(kFile, "wb"))
    {
      fwrite(text.data(), 1, text.size(), f);
      fclose(f);
    }
  }

  void Take()
  {
    s_text.clear();
    if (FILE *f = fopen(kFile, "rb"))
    {
      char text[1024];
      s_text.assign(text, fread(text, 1, sizeof(text), f));
      fclose(f);
      remove(kFile);
    }
  }

  void Draw()
  {
    if (s_text.empty())
      return;
    if (!ImGui::IsPopupOpen(kWindow))
      ImGui::OpenPopup(kWindow);
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    const float width = std::min(screen.x * 0.9f, 900.0f);
    ImGui::SetNextWindowPos(ImVec2(screen.x * 0.5f, screen.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(width, 0.0f));
    if (!ImGui::BeginPopupModal(kWindow, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove))
      return;
    ImGui::TextWrapped("%s", s_text.c_str());
    ImGui::Separator();
    if (ImGui::Button("OK", ImVec2(width * 0.32f, 0.0f)))
    {
      s_text.clear();
      ImGui::CloseCurrentPopup();
    }
    if (ImGui::IsWindowAppearing())
    {
      ImGui::SetNavCursorVisible(true);     // A does nothing without it
      ImGui::SetItemDefaultFocus();
    }
    ImGui::EndPopup();
  }
}

#endif // __SWITCH2__
