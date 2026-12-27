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
 * Rows.cpp
 *
 * Model3NX2 (December 2026). See Rows.h.
 */

#ifdef __SWITCH2__

#include "Rows.h"
#include "Themes.h"
#include "Pkgs/imgui/imgui_internal.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace Rows
{
  namespace
  {
    using Themes::Colour;

    constexpr float kSmall = 0.8f;      // of the normal type
    bool s_under = false;

    struct Row
    {
      ImGuiID id = 0;
      ImRect box, right;                // the whole line, and the part for the value
      bool seen = false, pressed = false;
    };

    float Unit() { return ImGui::GetFontSize(); }
    ImVec2 Pad() { return ImVec2(std::floor(Unit() * 0.6f), std::floor(Unit() * 0.42f)); }
    ImU32 Ink(Colour colour, float alpha = 1.0f) { return Themes::Get32(colour, alpha * ImGui::GetStyle().Alpha); }
    ImU32 Ink(ImGuiCol colour) { return ImGui::GetColorU32(colour); }
    // The accent, or something like it that can be told from the panel
    ImU32 Mark() { return ImGui::GetColorU32(ImGuiCol_NavCursor); }

    // The box of a line, its background and its texts. slider: it takes its input
    // itself, all others are buttons.
    Row Begin(const char *label, const char *about, float rightWidth, bool slider)
    {
      Row row;
      ImGuiWindow *window = ImGui::GetCurrentWindow();
      ImGuiContext &g = *ImGui::GetCurrentContext();
      const float width = std::max(std::floor(ImGui::GetContentRegionAvail().x), Unit() * 4.0f);
      const ImVec2 pad = Pad(), at = ImGui::GetCursorScreenPos();
      const float text = Unit(), small_ = std::floor(text * kSmall), gap = text;
      const float labelWidth = std::max(width - pad.x * 2.0f - (rightWidth > 0.0f ? rightWidth + gap : 0.0f), text * 4.0f);
      const char *end = ImGui::FindRenderedTextEnd(label);
      ImFont *font = ImGui::GetFont();
      const float labelHeight = font->CalcTextSizeA(text, FLT_MAX, labelWidth, label, end).y;
      const float aboutHeight = about && about[0] ? font->CalcTextSizeA(small_, FLT_MAX, labelWidth, about).y + std::floor(text * 0.12f) : 0.0f;
      const ImVec2 size(width, std::floor(labelHeight + aboutHeight + pad.y * 2.0f));

      // They stand close together: the box of the one under the cursor parts them
      ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, std::floor(text * 0.1f)));
      row.id = window->GetID(label);
      row.box = ImRect(at, ImVec2(at.x + size.x, at.y + size.y));
      row.right = ImRect(ImVec2(row.box.Max.x - pad.x - rightWidth, at.y + pad.y), ImVec2(row.box.Max.x - pad.x, at.y + pad.y + text));
      if (slider)
      {
        ImGui::ItemSize(size);
        row.seen = ImGui::ItemAdd(row.box, row.id);
      }
      else
      {
        ImGui::PushStyleColor(ImGuiCol_NavCursor, ImVec4(0, 0, 0, 0));      // the line itself lights up
        row.pressed = ImGui::InvisibleButton(label, size, ImGuiButtonFlags_EnableNav);
        ImGui::PopStyleColor();
        row.seen = ImGui::IsItemVisible();
      }
      ImGui::PopStyleVar();
      const bool focused = g.NavId == row.id && g.NavCursorVisible;
      // On the first line, show what stands above it, too
      if (focused && row.box.Min.y - window->DC.CursorStartPos.y < text * 2.5f && ImGui::GetScrollY() > 0.0f)
        ImGui::SetScrollY(0.0f);
      s_under = focused || ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
      if (!row.seen)
        return row;

      ImDrawList *draw = ImGui::GetWindowDrawList();
      if (s_under)
      {
        const float corner = Themes::Rounding();
        draw->AddRectFilled(row.box.Min, row.box.Max, Ink(ImGuiCol_Header), corner);
        draw->AddRect(row.box.Min, row.box.Max, Mark(), corner, 0, std::max(1.5f, text * 0.08f));
      }
      const ImVec2 p(at.x + pad.x, at.y + pad.y);
      draw->AddText(font, text, p, Ink(Colour::Text), label, end, labelWidth);
      if (aboutHeight > 0.0f)
        draw->AddText(font, small_, ImVec2(p.x, at.y + size.y - pad.y - aboutHeight + std::floor(text * 0.12f)), Ink(s_under ? Colour::Text : Colour::Dim, s_under ? 0.8f : 1.0f),
                      about, nullptr, labelWidth);
      return row;
    }

    // Text on the right, which ends in "..." where there is no room for it
    void Value(const Row &row, const char *text, float space, bool left = false)
    {
      const float middle = row.right.Min.y;
      std::string shown = text;
      const float room = row.right.GetWidth() - space;
      while (!shown.empty() && ImGui::CalcTextSize((shown + (shown.size() < std::string(text).size() ? "..." : "")).c_str()).x > room + 0.5f)
      {
        do shown.pop_back();
        while (!shown.empty() && (shown.back() & 0xc0) == 0x80);
      }
      if (shown != text)
        shown += "...";
      const float width = ImGui::CalcTextSize(shown.c_str()).x;
      ImGui::GetWindowDrawList()->AddText(ImVec2(left ? row.right.Min.x : row.right.Max.x - space - width, middle), s_under ? Ink(Colour::Text) : Mark(), shown.c_str());
    }

    // An arrow head at the right end. down: something opens below.
    void Arrow(const Row &row, bool down)
    {
      const float r = Unit() * 0.20f, x = row.right.Max.x - r, y = row.right.GetCenter().y;
      const ImVec2 points[3] = { down ? ImVec2(x - r * 1.5f, y - r * 0.7f) : ImVec2(x - r * 0.7f, y - r * 1.5f), down ? ImVec2(x, y + r * 0.8f) : ImVec2(x + r * 0.8f, y),
                                 down ? ImVec2(x + r * 1.5f, y - r * 0.7f) : ImVec2(x - r * 0.7f, y + r * 1.5f) };
      ImGui::GetWindowDrawList()->AddPolyline(points, 3, Ink(s_under ? Colour::Text : Colour::Dim), 0, std::max(1.5f, Unit() * 0.1f));
    }

    float Widest()              // a value may have this much of the line
    {
      return std::floor((ImGui::GetContentRegionAvail().x - Pad().x * 2.0f - Unit()) * 0.62f);
    }

    // Returns whether the value was changed. A step with the buttons is 5.
    bool SliderRow(const char *label, float *value, float low, float high, const char *text, const char *about)
    {
      const float unit = Unit();
      const float number = ImGui::CalcTextSize("-100%").x + unit * 0.5f;
      const float track = std::floor(std::min(unit * 11.0f, std::max(Widest() - number, unit * 4.0f)));
      const Row row = Begin(label, about, track + number, true);
      if (!row.seen)
        return false;

      ImGuiWindow *window = ImGui::GetCurrentWindow();
      ImGuiContext &g = *ImGui::GetCurrentContext();
      // The cursor is on the whole line, a pointer has to be on the track
      const float middle = row.right.GetCenter().y;
      const ImRect touch(ImVec2(row.right.Min.x, row.box.Min.y), ImVec2(row.right.Min.x + track, row.box.Max.y));
      const bool hovered = ImGui::ItemHoverable(touch, row.id, g.LastItemData.ItemFlags);
      const bool clicked = hovered && ImGui::IsMouseClicked(0, ImGuiInputFlags_None, row.id);
      if (clicked || g.NavActivateId == row.id)
      {
        if (clicked)
          ImGui::SetKeyOwner(ImGuiKey_MouseLeft, row.id);
        ImGui::SetActiveID(row.id, window);
        ImGui::SetFocusID(row.id, window);
        ImGui::FocusWindow(window);
        g.ActiveIdUsingNavDirMask |= (1 << ImGuiDir_Left) | (1 << ImGuiDir_Right);
      }
      const float before = *value;
      if (g.ActiveId == row.id && g.ActiveIdSource == ImGuiInputSource_Mouse)
      {
        if (g.IO.MouseDown[0])
          *value = std::round(low + (high - low) * std::clamp((g.IO.MousePos.x - touch.Min.x) / track, 0.0f, 1.0f));
        else
          ImGui::ClearActiveID();
      }
      else if (g.ActiveId == row.id)
      {
        const float right = ImGui::GetNavTweakPressedAmount(ImGuiAxis_X);
        if (right != 0.0f)
          *value = std::clamp(right > 0.0f ? std::floor(*value / 5.0f) * 5.0f + 5.0f : std::ceil(*value / 5.0f) * 5.0f - 5.0f, low, high);
        if (g.NavActivatePressedId == row.id && !g.ActiveIdIsJustActivated)
          ImGui::ClearActiveID();         // the button that began it ends it
      }
      const bool changed = *value != before;
      if (changed)
        ImGui::MarkItemEdited(row.id);

      const bool active = g.ActiveId == row.id;
      ImDrawList *draw = ImGui::GetWindowDrawList();
      const float round = std::floor(unit * 0.38f), thick = std::floor(unit * 0.26f);
      const float x = touch.Min.x + round + (track - round * 2.0f) * std::clamp((before - low) / (high - low), 0.0f, 1.0f);
      draw->AddRectFilled(ImVec2(touch.Min.x, middle - thick * 0.5f), ImVec2(touch.Max.x, middle + thick * 0.5f), Ink(Colour::Dim, 0.45f), thick * 0.5f);
      draw->AddRectFilled(ImVec2(touch.Min.x, middle - thick * 0.5f), ImVec2(x, middle + thick * 0.5f), Mark(), thick * 0.5f);
      draw->AddCircleFilled(ImVec2(x, middle), round, active ? Ink(Colour::Text) : Mark());
      if (active)
        draw->AddCircle(ImVec2(x, middle), round * 1.25f, Mark(), 0, std::max(2.0f, unit * 0.12f));
      Value(row, text, 0.0f);
      return changed;
    }
  }

  void Heading(const char *text)
  {
    const float unit = Unit(), size = std::floor(unit * 0.86f);
    const bool first = ImGui::GetCursorPosY() <= ImGui::GetCursorStartPos().y + 1.0f;
    const float above = first ? 0.0f : std::floor(unit * 0.55f);
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const float x = at.x + Pad().x, width = ImGui::GetContentRegionAvail().x;
    ImDrawList *draw = ImGui::GetWindowDrawList();
    draw->AddText(ImGui::GetFont(), size, ImVec2(x, at.y + above), Mark(), text);
    ImGui::Dummy(ImVec2(width, above + size + std::floor(unit * 0.15f)));
  }

  void Note(const char *text)
  {
    if (!text || !text[0])
      return;
    const float size = std::floor(Unit() * kSmall);
    const float width = ImGui::GetContentRegionAvail().x, room = std::max(width - Pad().x * 2.0f, 1.0f);
    const ImVec2 at = ImGui::GetCursorScreenPos();
    ImFont *font = ImGui::GetFont();
    ImGui::GetWindowDrawList()->AddText(font, size, ImVec2(at.x + Pad().x, at.y), Ink(Colour::Dim), text, nullptr, room);
    ImGui::Dummy(ImVec2(width, font->CalcTextSizeA(size, FLT_MAX, room, text).y + std::floor(Unit() * 0.2f)));
  }

  bool Switch(const char *label, bool *value, const char *about)
  {
    const float height = std::floor(Unit() * 1.05f), width = std::floor(height * 1.85f);
    const Row row = Begin(label, about, width, false);
    if (row.pressed)
      *value = !*value;
    if (!row.seen)
      return row.pressed;
    const float middle = row.right.GetCenter().y, corner = std::min(Themes::Rounding() * 1.6f, height * 0.5f);
    const ImVec2 p(row.right.Min.x, std::floor(middle - height * 0.5f)), q(row.right.Max.x, p.y + height);
    const float in = std::floor(height * 0.16f), knob = height - in * 2.0f;
    ImDrawList *draw = ImGui::GetWindowDrawList();
    if (*value)
    {
      draw->AddRectFilled(p, q, Mark(), corner);
      draw->AddRectFilled(ImVec2(q.x - in - knob, p.y + in), ImVec2(q.x - in, q.y - in), Ink(Colour::OnAccent), std::max(corner - in, 0.0f));
    }
    else
    {
      draw->AddRect(p, q, Ink(Colour::Dim), corner, 0, std::max(1.5f, Unit() * 0.08f));
      draw->AddRectFilled(ImVec2(p.x + in, p.y + in), ImVec2(p.x + in + knob, q.y - in), Ink(Colour::Dim), std::max(corner - in, 0.0f));
    }
    return row.pressed;
  }

  bool Choice(const char *label, int *index, const char *const *names, int count, const char *about)
  {
    const float arrow = std::floor(Unit() * 0.9f);
    float widest = 0.0f;
    for (int i = 0; i < count; i++)
      widest = std::max(widest, ImGui::CalcTextSize(names[i]).x);
    const char *current = *index >= 0 && *index < count ? names[*index] : "";
    // Without a name the value begins at the left
    const bool bare = ImGui::FindRenderedTextEnd(label) == label;
    const float width = bare ? ImGui::GetContentRegionAvail().x - Pad().x * 2.0f : std::min(std::ceil(ImGui::CalcTextSize(current).x) + arrow, Widest());
    const Row row = Begin(label, about, width, false);
    const bool under = s_under;
    if (row.seen)
    {
      Value(row, current, arrow, bare);
      Arrow(row, true);
    }

    const ImGuiID popup = ImHashStr("##choice", 0, row.id);
    if (row.pressed)
      ImGui::OpenPopupEx(popup, ImGuiPopupFlags_None);
    const ImVec2 pad = Pad();
    const float list = std::min(widest + pad.x * 2.0f + ImGui::GetStyle().ScrollbarSize, row.box.GetWidth());
    bool changed = false;
    if (ImGui::IsPopupOpen(popup, ImGuiPopupFlags_None))
    {
      const ImRect from(ImVec2(row.box.Max.x - list, row.box.Min.y), row.box.Max);
      if (ImGui::BeginComboPopup(popup, from, ImGuiComboFlags_HeightLarge))
      {
        for (int i = 0; i < count; i++)
        {
          ImGui::PushID(i);
          if (ImGui::Selectable(names[i], i == *index) && i != *index)
          {
            *index = i;
            changed = true;
          }
          if (i == *index)
            ImGui::SetItemDefaultFocus();
          ImGui::PopID();
        }
        ImGui::EndCombo();
      }
    }
    s_under = under;
    return changed;
  }

  bool Slider(const char *label, int *value, int low, int high, const char *format, const char *about)
  {
    char text[32];
    std::snprintf(text, sizeof(text), format, *value);
    float v = float(*value);
    if (!SliderRow(label, &v, float(low), float(high), text, about))
      return false;
    *value = int(std::lround(v));
    return true;
  }

  bool Slider(const char *label, float *value, float low, float high, const char *format, const char *about)
  {
    char text[32];
    std::snprintf(text, sizeof(text), format, double(*value));
    if (!SliderRow(label, value, low, high, text, about))
      return false;
    *value += 0.0f;               // no -0
    return true;
  }

  bool Press(const char *label, const char *value, const char *about)
  {
    const float arrow = std::floor(Unit() * 0.7f);
    const float width = value[0] ? std::min(std::ceil(ImGui::CalcTextSize(value).x) + arrow, Widest()) : arrow;
    const Row row = Begin(label, about, width, false);
    if (row.seen)
    {
      if (value[0])
        Value(row, value, arrow);
      Arrow(row, false);
    }
    return row.pressed;
  }

  float Indent()
  {
    return Pad().x;
  }

  bool Under()
  {
    return s_under;
  }
}

#endif // __SWITCH2__
