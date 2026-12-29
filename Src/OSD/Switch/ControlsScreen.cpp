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
 * ControlsScreen.cpp
 *
 * Model3NX2 (December 2026). See ControlsScreen.h.
 */

#ifdef __SWITCH2__

#include "ControlsScreen.h"
#include "GameButtons.h"
#include "SwitchAim.h"
#include "SwitchPads.h"
#include "SwitchPlatform.h"
#include "Themes.h"
#include "OSD/Logger.h"
#include "Pkgs/imgui/imgui.h"
#include "Pkgs/imgui/imgui_impl_opengl3.h"

#include <GL/glew.h>
#include <SDL.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <exception>
#include <map>
#include <thread>
#include <vector>

using namespace PadLayout;

namespace ControlsScreen
{
  namespace
  {
    enum class Phase { Loading, Ready, Menu, Guest /* on the other console, see Picture() */ };

    ImGuiContext *s_ctx = nullptr;
    SDL_Window *s_window = nullptr;
    Game s_game;
    Util::Config::Node s_config("Global");
    double s_clock = 0.0;                 // seconds, for what moves
    AimStep s_step;                       // while the game is ready
    int s_guestHold = -1;                 // while the other player's screen is drawn

    /*
     * A Joy-Con, upright: 1 wide, kHeight high, from its upper left corner. The
     * rail is on the right of the left one and on the left of the right one.
     */
    constexpr float kHeight = 2.75f;

    struct Place
    {
      bool left;                          // which one
      bool sideways;                      // with the rail up
      float x, y, size;                   // upper left corner on the screen, width of an upright one

      ImVec2 At(float u, float v) const
      {
        if (!sideways)
          return ImVec2(x + u * size, y + v * size);
        return left ? ImVec2(x + v * size, y + (1.0f - u) * size) : ImVec2(x + (kHeight - v) * size, y + u * size);
      }
    };

    // Where a button is, in that measure
    bool Spot(uint64_t button, bool left, ImVec2 &spot, float &radius)
    {
      constexpr float apart = 0.225f;
      radius = 0.112f;
      const ImVec2 cross(0.5f, 1.32f), letters(0.5f, 0.68f);
      const float shoulder = left ? 0.52f : 0.48f;
      struct Known { uint64_t button; bool left; ImVec2 at; float radius; };
      const Known known[] = {
        { ZL, true, { shoulder, -0.215f }, 0.10f }, { L, true, { shoulder, -0.055f }, 0.08f },
        { Minus, true, { 0.74f, 0.24f }, 0.075f }, { StickL, true, { 0.5f, 0.68f }, 0.235f },
        { Up, true, { cross.x, cross.y - apart }, radius }, { Down, true, { cross.x, cross.y + apart }, radius },
        { Left, true, { cross.x - apart, cross.y }, radius }, { Right, true, { cross.x + apart, cross.y }, radius },
        { LeftSL, true, { 1.035f, 0.95f }, 0.05f }, { LeftSR, true, { 1.035f, 1.80f }, 0.05f },
        { ZR, false, { shoulder, -0.215f }, 0.10f }, { R, false, { shoulder, -0.055f }, 0.08f },
        { Plus, false, { 0.26f, 0.24f }, 0.075f }, { StickR, false, { 0.5f, 1.32f }, 0.235f },
        { X, false, { letters.x, letters.y - apart }, radius }, { B, false, { letters.x, letters.y + apart }, radius },
        { Y, false, { letters.x - apart, letters.y }, radius }, { A, false, { letters.x + apart, letters.y }, radius },
        { RightSR, false, { -0.035f, 0.95f }, 0.05f }, { RightSL, false, { -0.035f, 1.80f }, 0.05f },
      };
      for (const Known &k : known)
      {
        if (k.button == button && k.left == left)
        {
          spot = k.at;
          radius = k.radius;
          return true;
        }
      }
      return false;
    }

    const uint64_t kLeftOnes[] = { ZL, L, Minus, StickL, Up, Left, Right, Down, LeftSL, LeftSR };
    const uint64_t kRightOnes[] = { ZR, R, Plus, X, Y, A, B, StickR, RightSL, RightSR };

    // What a button does, and a line to it
    struct Callout
    {
      ImVec2 from;                        // the button, on the screen
      float radius;
      std::string key, text;
      ImVec2 to;                          // the label
      bool toLeft;
      ImVec2 arrow = ImVec2(0, 0);        // D-pad button: where its arrow points as the Joy-Con is held
    };

    // What moving a stick does
    std::string StickText(const Util::Config::Node &config, const Game &game, Group group, bool leftStick, bool alone)
    {
      const bool first = leftStick || alone;
      if (GameButtons::Is(game, "desert"))
        return leftStick && !alone ? "Steer" : alone ? "Steer / barrel" : "Barrel";
      if (GameButtons::Is(game, "waverunr"))
        return first ? "Steer / lean" : "Lean";
      if (GameButtons::Is(game, "powsled"))
        return "";
      switch (group)
      {
      case Shooting:
        return first && config["AimSourceP1"].ValueAsDefault<int>(0) == SwitchAim::Stick ? "Aim" : "";
      case Driving:    return first ? "Steer" : "";
      case Fighting:
      case Soccer:
      case Spikeout:   return first ? "Move" : "";
      case TwinSticks: return first ? "Move" : "";
      case Fishing:    return first ? "Rod" : "Second stick";
      case Ski:        return first ? "Steer" : "";
      case Truck:      return first ? "Lever, up and down" : "";
      default:         return "";
      }
    }

    // All that is done with one button
    std::string Does(const Util::Config::Node &config, const Game &game, Group group, Hold hold, uint64_t button)
    {
      std::string text;
      for (int a = 0; a < ActionCount; a++)
      {
        // The operator's buttons are not for playing
        if (a == Service || a == Test || !GameButtons::InGame(game, a) || !(GameButtons::Read(config, group, hold, a) & button))
          continue;
        const std::string label = GameButtons::Label(game, a);
        if (text.find(label) == std::string::npos)
          text += (text.empty() ? "" : " / ") + label;
      }
      return text;
    }

    ImU32 Mix(Themes::Colour a, Themes::Colour b, float t)
    {
      const ImVec4 x = Themes::Get(a), y = Themes::Get(b);
      return ImGui::ColorConvertFloat4ToU32(ImVec4(x.x + (y.x - x.x) * t, x.y + (y.y - x.y) * t, x.z + (y.z - x.z) * t, 1.0f));
    }

    // The console's font is wider than most, and labels come from the settings.
    // So nothing here is drawn without a width it has to stay within: what is
    // too long gets smaller.
#ifdef CONTROLS_SCREEN_TEST
    struct Extent { ImVec2 p, q; std::string text; };
    std::vector<Extent> s_extents;        // where everything stands, for the test
    void Stands(const ImVec2 &p, const ImVec2 &q, const std::string &text) { s_extents.push_back({ p, q, text }); }
#else
    void Stands(const ImVec2 &, const ImVec2 &, const std::string &) {}
#endif

    float Width(const std::string &text, float size)
    {
      return ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, 0.0f, text.c_str()).x;
    }

    // The size at which it fits, at most the one that is wanted
    float Fit(const std::string &text, float size, float room)
    {
      const float width = Width(text, size);
      return width > room ? size * std::max(room, 1.0f) / width : size;
    }

    enum class Side { Left, Middle, Right };        // where x is

    // Returns the width
    float Line(ImDrawList *draw, Side side, float x, float middle, float room, float size, ImU32 colour, const std::string &text)
    {
      size = Fit(text, size, room);
      const float width = Width(text, size), left = side == Side::Left ? x : side == Side::Right ? x - width : x - width * 0.5f;
      draw->AddText(ImGui::GetFont(), size, ImVec2(left, middle - size * 0.5f), colour, text.c_str());
      Stands(ImVec2(left, middle - size * 0.5f), ImVec2(left + width, middle + size * 0.5f), text);
      return width;
    }

    // A letter on a button
    void Text(ImDrawList *draw, const ImVec2 &middle, float size, ImU32 colour, const char *text)
    {
      const ImVec2 area = ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, 0.0f, text);
      draw->AddText(ImGui::GetFont(), size, ImVec2(middle.x - area.x * 0.5f, middle.y - area.y * 0.5f), colour, text);
    }

    // The console's font has no bold letters: the text is drawn a few times,
    // each a little further to the right. Returns its width.
    float Bold(ImDrawList *draw, const ImVec2 &at, float size, ImU32 colour, const char *text)
    {
      const float more = size * 0.055f;
      for (int i = 0; i < 4; i++)
        draw->AddText(ImGui::GetFont(), size, ImVec2(at.x + more * float(i) / 3.0f, at.y), colour, text);
      return ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, 0.0f, text).x + more;
    }

    // A line in which *this* is bold and underlined
    void Marked(ImDrawList *draw, const ImVec2 &middle, float room, float size, ImU32 colour, ImU32 strong, const std::string &text)
    {
      std::vector<std::string> parts(1);
      for (const char c : text)
      {
        if (c == '*')
          parts.emplace_back();
        else
          parts.back() += c;
      }
      float big = size * 1.12f;
      const auto width = [&](size_t i) { return ImGui::GetFont()->CalcTextSizeA(i & 1 ? big : size, FLT_MAX, 0.0f, parts[i].c_str()).x + (i & 1 ? big * 0.055f : 0.0f); };
      float whole = 0.0f;
      for (size_t i = 0; i < parts.size(); i++)
        whole += width(i);
      if (whole > room)
      {
        size *= room / whole;
        big *= room / whole;
        whole = room;
      }
      float x = middle.x - whole * 0.5f;
      Stands(ImVec2(x, middle.y - big * 0.53f), ImVec2(x + whole, middle.y + big * 0.6f), text);
      for (size_t i = 0; i < parts.size(); i++)
      {
        const float w = width(i);
        if (i & 1)
        {
          Bold(draw, ImVec2(x, middle.y - big * 0.53f), big, strong, parts[i].c_str());
          draw->AddRectFilled(ImVec2(x, middle.y + big * 0.50f), ImVec2(x + w, middle.y + big * 0.50f + std::max(size * 0.09f, 1.5f)), colour);
        }
        else
          draw->AddText(ImGui::GetFont(), size, ImVec2(x, middle.y - size * 0.5f), colour, parts[i].c_str());
        x += w;
      }
    }

    // A rounded box given by its corners in the Joy-Con's measure
    void Box(ImDrawList *draw, const Place &place, ImVec2 a, ImVec2 b, float rounding, ImU32 fill, ImU32 line, float width)
    {
      const ImVec2 p = place.At(a.x, a.y), q = place.At(b.x, b.y);
      const ImVec2 low(std::min(p.x, q.x), std::min(p.y, q.y)), high(std::max(p.x, q.x), std::max(p.y, q.y));
      draw->AddRectFilled(low, high, fill, rounding * place.size);
      draw->AddRect(low, high, line, rounding * place.size, 0, width);
    }

    // A simple drawing: the shape, the stick and the buttons. Those that do
    // something are filled. First the body, then, over the lines, the buttons.
    void DrawJoyCon(ImDrawList *draw, const Place &place, uint64_t used, bool buttons)
    {
      using Themes::Colour;
      const float width = std::max(place.size * 0.016f, 1.0f);
      const ImU32 body = Mix(Colour::Solid, Colour::Text, 0.13f), edge = Mix(Colour::Solid, Colour::Text, 0.45f);
      const ImU32 idle = Mix(Colour::Solid, Colour::Text, 0.24f), busy = Themes::Get32(Colour::Accent);
      const ImU32 onIdle = Mix(Colour::Solid, Colour::Text, 0.6f), onBusy = Themes::Get32(Colour::OnAccent);
      const bool left = place.left;
      const auto fill = [&](uint64_t b) { return used & b ? busy : idle; };
      const auto on = [&](uint64_t b) { return used & b ? onBusy : onIdle; };

      if (!buttons)
      {
        // Behind the body: the shoulder buttons and the two on the rail
        const float u0 = left ? 0.16f : 0.04f, u1 = left ? 0.96f : 0.84f;
        Box(draw, place, { u0 + 0.06f, -0.30f }, { u1 - 0.06f, -0.05f }, 0.09f, fill(left ? ZL : ZR), edge, width);
        Box(draw, place, { u0, -0.12f }, { u1, 0.10f }, 0.09f, fill(left ? L : R), edge, width);
        const float r0 = left ? 0.96f : -0.07f, r1 = left ? 1.07f : 0.04f;
        Box(draw, place, { r0, 0.74f }, { r1, 1.16f }, 0.04f, fill(left ? LeftSL : RightSR), edge, width);
        Box(draw, place, { r0, 1.59f }, { r1, 2.01f }, 0.04f, fill(left ? LeftSR : RightSL), edge, width);

        // The body: round on the outer side
        constexpr float round = 0.42f, tight = 0.07f, pi = 3.14159265f;
        std::vector<ImVec2> outline;
        const auto corner = [&](float u, float v, float r, float from) {
          for (int i = 0; i <= 12; i++)
          {
            const float angle = from + pi * 0.5f * i / 12.0f;
            outline.push_back(place.At(u + r * std::cos(angle), v + r * std::sin(angle)));
          }
        };
        const float rl = left ? round : tight, rr = left ? tight : round;
        corner(rl, rl, rl, pi);
        corner(1.0f - rr, rr, rr, pi * 1.5f);
        corner(1.0f - rr, kHeight - rr, rr, 0.0f);
        corner(rl, kHeight - rl, rl, pi * 0.5f);
        draw->AddConcavePolyFilled(outline.data(), int(outline.size()), body);
        draw->AddPolyline(outline.data(), int(outline.size()), edge, ImDrawFlags_Closed, width);
        return;
      }

      const float letter = place.size * 0.15f;
      ImVec2 spot;
      float radius;
      for (const uint64_t b : { left ? StickL : StickR })
      {
        Spot(b, left, spot, radius);
        const ImVec2 at = place.At(spot.x, spot.y);
        draw->AddCircleFilled(at, radius * place.size, Mix(Colour::Solid, Colour::Text, 0.04f));
        draw->AddCircle(at, radius * place.size, edge, 0, width);
        draw->AddCircleFilled(at, radius * place.size * 0.68f, fill(b));
        draw->AddCircle(at, radius * place.size * 0.68f, edge, 0, width);
      }
      for (const uint64_t b : left ? std::vector<uint64_t>{ Up, Down, Left, Right } : std::vector<uint64_t>{ A, B, X, Y })
      {
        Spot(b, left, spot, radius);
        const ImVec2 at = place.At(spot.x, spot.y);
        draw->AddCircleFilled(at, radius * place.size, fill(b));
        draw->AddCircle(at, radius * place.size, edge, 0, width);
        if (left)
        {
          // An arrow that turns with the Joy-Con
          const float du = b == Left ? -1.0f : b == Right ? 1.0f : 0.0f, dv = b == Up ? -1.0f : b == Down ? 1.0f : 0.0f;
          const float s = radius * 0.5f;
          draw->AddTriangleFilled(place.At(spot.x + du * s, spot.y + dv * s), place.At(spot.x - du * s * 0.6f + dv * s, spot.y - dv * s * 0.6f + du * s),
                                  place.At(spot.x - du * s * 0.6f - dv * s, spot.y - dv * s * 0.6f - du * s), on(b));
        }
        else
          Text(draw, at, letter, on(b), b == A ? "A" : b == B ? "B" : b == X ? "X" : "Y");
      }
      const uint64_t sign = left ? Minus : Plus;
      Spot(sign, left, spot, radius);
      const ImVec2 at = place.At(spot.x, spot.y);
      draw->AddCircleFilled(at, radius * place.size, fill(sign));
      const float arm = radius * place.size * 0.55f, thick = std::max(place.size * 0.03f, 1.5f);
      draw->AddLine(ImVec2(at.x - arm, at.y), ImVec2(at.x + arm, at.y), on(sign), thick);
      if (!left)
        draw->AddLine(ImVec2(at.x, at.y - arm), ImVec2(at.x, at.y + arm), on(sign), thick);
    }

    float Across(const ImVec2 &a, const ImVec2 &b, const ImVec2 &c)
    {
      return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    }

    bool Cross(const ImVec2 &a, const ImVec2 &b, const ImVec2 &c, const ImVec2 &d)
    {
      return Across(a, b, c) * Across(a, b, d) < 0.0f && Across(c, d, a) * Across(c, d, b) < 0.0f;
    }

    float Distance(const ImVec2 &p, const ImVec2 &a, const ImVec2 &b)
    {
      const ImVec2 d(b.x - a.x, b.y - a.y);
      const float t = std::clamp(((p.x - a.x) * d.x + (p.y - a.y) * d.y) / std::max(d.x * d.x + d.y * d.y, 1.0f), 0.0f, 1.0f);
      return std::hypot(p.x - a.x - d.x * t, p.y - a.y - d.y * t);
    }

    // Which label goes to which place of its column, so that the lines do not
    // cross and do not run over other buttons
    void Arrange(std::vector<Callout> &all, bool toLeft, float x, float top, float bottom, float most, float knee)
    {
      std::vector<Callout *> column;
      for (Callout &c : all)
      {
        if (c.toLeft == toLeft)
          column.push_back(&c);
      }
      if (column.empty())
        return;
      std::sort(column.begin(), column.end(), [](const Callout *a, const Callout *b) { return a->from.y < b->from.y; });
      const float step = std::min(most, (bottom - top) / float(column.size()));
      const float length = step * float(column.size() - 1);
      const float highest = top + step * 0.5f, lowest = std::max(bottom - step * 0.5f - length, highest);
      float first = highest;
      const float side = toLeft ? 1.0f : -1.0f;
      const auto place = [&] {
        for (size_t i = 0; i < column.size(); i++)
          column[i]->to = ImVec2(x, first + step * float(i));
      };
      const auto cost = [&] {
        float sum = 0.0f;
        for (size_t i = 0; i < column.size(); i++)
        {
          const Callout &c = *column[i];
          const ImVec2 bend(c.to.x + side * knee, c.to.y);
          sum += std::hypot(bend.x - c.from.x, bend.y - c.from.y);
          for (const Callout &other : all)
          {
            if (&other == &c)
              continue;
            const float near = Distance(other.from, c.from, bend) - other.radius;
            sum += near < 0.0f ? 400.0f - near * 4.0f : 0.0f;
            if (other.toLeft == toLeft)
            {
              const ImVec2 otherBend(other.to.x + side * knee, other.to.y);
              sum += Cross(c.from, bend, other.from, otherBend) ? 1000.0f : 0.0f;
            }
          }
        }
        return sum;
      };
      // Every height for the column, and the best order there
      const std::vector<Callout *> sorted = column;
      std::vector<Callout *> bestColumn = column;
      float bestOfAll = FLT_MAX, bestFirst = first;
      constexpr int kHeights = 24;
      for (int h = 0; h <= kHeights; h++)
      {
        first = highest + (lowest - highest) * float(h) / kHeights;
        column = sorted;
        place();
        float best = cost();
        for (bool better = true; better;)
        {
          better = false;
          for (size_t i = 0; i < column.size(); i++)
          {
            for (size_t j = i + 1; j < column.size(); j++)
            {
              std::swap(column[i], column[j]);
              place();
              const float now = cost();
              if (now < best - 0.5f)
              {
                best = now;
                better = true;
              }
              else
              {
                std::swap(column[i], column[j]);
                place();
              }
            }
          }
        }
        if (best < bestOfAll)
        {
          bestOfAll = best;
          bestFirst = first;
          bestColumn = column;
        }
      }
      first = bestFirst;
      column = bestColumn;
      place();
    }

    // The same for both columns, worked out once for each arrangement
    void ArrangeBoth(std::vector<Callout> &all, float left, float right, float top, float bottom, float most, float knee)
    {
      std::string key = std::to_string(top) + " " + std::to_string(bottom);
      for (const Callout &c : all)
        key += " " + std::to_string(c.from.x) + " " + std::to_string(c.from.y);
      static std::map<std::string, std::vector<ImVec2>> s_known;
      const auto known = s_known.find(key);
      if (known != s_known.end())
      {
        for (size_t i = 0; i < all.size(); i++)
          all[i].to = known->second[i];
        return;
      }
      Arrange(all, true, left, top, bottom, most, knee);
      Arrange(all, false, right, top, bottom, most, knee);
      if (s_known.size() > 16)
        s_known.clear();
      std::vector<ImVec2> &places = s_known[key];
      for (const Callout &c : all)
        places.push_back(c.to);
    }

    void Arrow(ImDrawList *draw, const ImVec2 &at, const ImVec2 &to)
    {
      const float unit = ImGui::GetFontSize() * 0.24f;
      const ImVec2 d(to.x * unit, to.y * unit), back(at.x - d.x * 0.7f, at.y - d.y * 0.7f);
      draw->AddTriangleFilled(ImVec2(at.x + d.x, at.y + d.y), ImVec2(back.x - d.y, back.y + d.x), ImVec2(back.x + d.y, back.y - d.x),
                              Themes::Get32(Themes::Colour::Text));
    }

    // A key at the bottom of the screen. Without a name: the arrow that points
    // to the right, which is there on a left Joy-Con however it is held.
    float Hint(ImDrawList *draw, float x, float y, const char *key)
    {
      const float width = Themes::DrawKey(draw, x, y, key);
      const float half = ImGui::GetFontSize() * 0.575f;
      Stands(ImVec2(x, y - half), ImVec2(x + width, y + half), std::string("[") + key + "]");
      if (!*key)
        Arrow(draw, ImVec2(x + width * 0.5f, y), ImVec2(1, 0));
      return width;
    }

    void DrawCallouts(ImDrawList *draw, const std::vector<Callout> &all, float knee, float scale, bool lines = true)
    {
      using Themes::Colour;
      const float unit = ImGui::GetFontSize();
      for (const Callout &c : all)
      {
        const float side = c.toLeft ? 1.0f : -1.0f;
        const ImVec2 bend(c.to.x + side * knee, c.to.y);
        const float length = std::max(std::hypot(bend.x - c.from.x, bend.y - c.from.y), 1.0f);
        const ImVec2 start(c.from.x + (bend.x - c.from.x) * c.radius / length, c.from.y + (bend.y - c.from.y) * c.radius / length);
        const ImVec2 line[] = { start, bend, ImVec2(c.to.x + side * 6.0f * scale, c.to.y) };
        if (lines)
        {
          draw->AddPolyline(line, 3, Themes::Get32(Colour::Dim, 0.85f), 0, 1.6f * scale);
          draw->AddCircleFilled(start, 2.8f * scale, Themes::Get32(Colour::Text));
        }
        const float key = Themes::KeyWidth(c.key.c_str()), gap = 9.0f * scale, margin = 16.0f * scale;
        const float left = c.toLeft ? c.to.x - key : c.to.x;
        Stands(ImVec2(left, c.to.y - unit * 0.575f), ImVec2(left + key, c.to.y + unit * 0.575f), "[" + c.key + "]");
        const auto arrow = [&](float x) {
          if (c.arrow.x != 0.0f || c.arrow.y != 0.0f)
            Arrow(draw, ImVec2(x + key * 0.5f, c.to.y), c.arrow);
        };
        if (c.toLeft)
        {
          arrow(c.to.x - key);
          Themes::DrawKey(draw, c.to.x - key, c.to.y, c.key.c_str());
          Line(draw, Side::Right, left - gap, c.to.y, left - gap - margin, unit, Themes::Get32(Colour::Text), c.text);
        }
        else
        {
          Themes::DrawKey(draw, c.to.x, c.to.y, c.key.c_str());
          arrow(c.to.x);
          Line(draw, Side::Left, left + key + gap, c.to.y, ImGui::GetIO().DisplaySize.x - margin - (left + key + gap), unit, Themes::Get32(Colour::Text), c.text);
        }
      }
    }

    const char *KeyName(uint64_t button)
    {
      switch (button)
      {
      case ZL: return "ZL";         case ZR: return "ZR";
      case L: return "L";           case R: return "R";
      case Minus: return "-";       case Plus: return "+";
      case A: return "A";           case B: return "B";
      case X: return "X";           case Y: return "Y";
      case Up: return "Up";         case Down: return "Down";
      case Left: return "Left";     case Right: return "Right";
      case LeftSL: case RightSL: return "SL";
      case LeftSR: case RightSR: return "SR";
      default: return "Stick";
      }
    }

    // The lines of one Joy-Con. Returns the buttons that do something.
    uint64_t AddCallouts(std::vector<Callout> &all, const Util::Config::Node &config, const Game &game, Group group, const Place &place, Hold hold)
    {
      uint64_t used = 0;
      const bool left = place.left, alone = hold != Pair;
      const ImVec2 middle = place.At(0.5f, kHeight * 0.5f);
      const auto add = [&](uint64_t button, ImVec2 spot, float radius, const std::string &key, const std::string &text) {
        used |= button;
        const ImVec2 at = place.At(spot.x, spot.y);
        // Upright: outwards. Sideways: to the nearer side.
        Callout c = { at, radius * place.size, key, text, {}, left };
        // Sideways: the stick to the left, the four buttons to the right
        if (place.sideways)
          c.toLeft = button == StickL || button == StickR || button == Minus || button == ZL || button == L ? true :
                     button & (LeftSL | LeftSR | RightSL | RightSR) ? at.x < middle.x : false;
        if (button & (Up | Down | Left | Right))
        {
          // The arrow as it is seen, like on the Joy-Con itself
          const float du = button == Left ? -1.0f : button == Right ? 1.0f : 0.0f, dv = button == Up ? -1.0f : button == Down ? 1.0f : 0.0f;
          const ImVec2 to = place.At(spot.x + du, spot.y + dv);
          c.key.clear();
          c.arrow = ImVec2((to.x - at.x) / place.size, (to.y - at.y) / place.size);
        }
        all.push_back(c);
      };
      for (const uint64_t button : left ? kLeftOnes : kRightOnes)
      {
        ImVec2 spot;
        float radius;
        if (!Spot(button, left, spot, radius))
          continue;
        std::string text = Does(config, game, group, hold, button);
        if (button == StickL || button == StickR)
        {
          std::string moves = StickText(config, game, group, left, alone);
          // Its directions can be buttons, too
          const uint64_t directions = left ? LStickLeft | LStickUp | LStickRight | LStickDown : RStickLeft | RStickUp | RStickRight | RStickDown;
          const std::string tilted = Does(config, game, group, hold, directions);
          if (tilted == "Barrel up / Barrel down")
            ;                             // said already
          else if (tilted == "Turn left / Turn right")
            moves += std::string(moves.empty() ? "" : " / ") + "Turn";
          else if (!tilted.empty())
            moves += (moves.empty() ? "" : " / ") + tilted;
          if (!text.empty())
            text = moves.empty() ? "Press: " + text : moves + " / press: " + text;
          else
            text = moves;
        }
        if (!text.empty())
          add(button, spot, radius, KeyName(button), text);
      }
      // The D-pad of a pair moves, too
      if (left && !alone && (group == Fighting || group == Soccer || group == Spikeout || group == TwinSticks) && !(used & (Up | Down | Left | Right)))
      {
        used |= Up | Down | Left | Right;
        const ImVec2 at = place.At(0.5f, 1.32f);
        all.push_back({ at, 0.34f * place.size, "D-pad", "Move", {}, true });
      }
      return used;
    }

    bool MeantForOne(Group group)
    {
      return group == Shooting || group == Fighting || group == Soccer || group == Truck;
    }

    // What the controller of the first player there is looks like. Before the
    // controllers are chosen: what the game is meant for.
    Hold ShownHold(Group group, bool known)
    {
      if (s_guestHold >= 0)
        return Hold(s_guestHold);
      const SwitchPads::View &view = SwitchPads::Get(SwitchPads::Get(0).connected ? 0 : 1);
      if (known && view.connected)
        return view.hold;
      return MeantForOne(group) ? RightAlone : Pair;
    }

    const char *PauseText(bool single)
    {
      return single ? "Hold + or - for a second: pause menu" : "+ and - together: pause menu";
    }

    // The box at the foot: how it is played now, and that there is another way
    struct Way { const char *title; std::string first, second; };

    void DrawWays(ImDrawList *draw, const Way &now, const Way &other, const ImVec2 &p, const ImVec2 &q, float s)
    {
      using Themes::Colour;
      Themes::DrawPanel(draw, p, q);
      const float unit = ImGui::GetFontSize(), middle = (p.x + q.x) * 0.5f, height = q.y - p.y;
      draw->AddLine(ImVec2(middle, p.y + 12.0f * s), ImVec2(middle, q.y - 12.0f * s), Themes::Get32(Colour::Dim, 0.5f), std::max(s, 1.0f));
      // The same size on both sides, whichever has the longest line
      const float room = middle - p.x - 40.0f * s;
      float title = std::min(unit * 0.95f, height * 0.27f), text = std::min(unit * 0.86f, height * 0.25f);
      for (const Way *way : { &now, &other })
      {
        title = Fit(way->title, title, room - title * 0.1f);
        text = std::min(Fit(way->first, text, room), Fit(way->second, text, room));
      }
      for (const Way *way : { &now, &other })
      {
        const float x = (way == &now ? p.x : middle) + 20.0f * s, y = p.y + height * 0.22f;
        const float width = Bold(draw, ImVec2(x, y - title * 0.5f), title, Themes::Get32(way == &now ? Colour::Accent : Colour::Text), way->title);
        Stands(ImVec2(x, y - title * 0.5f), ImVec2(x + width, y + title * 0.5f), way->title);
        Line(draw, Side::Left, x, p.y + height * 0.51f, room, text, Themes::Get32(Colour::Text), way->first);
        Line(draw, Side::Left, x, p.y + height * 0.78f, room, text, Themes::Get32(Colour::Text), way->second);
      }
    }

    // For gun games
    void DrawAiming(ImDrawList *draw, const Util::Config::Node &config, Hold hold, const ImVec2 &p, const ImVec2 &q, float s)
    {
      const int source = std::clamp(config["AimSourceP1"].ValueAsDefault<int>(0), 0, 2);
      std::string center;
      for (const uint64_t b : { L, R, StickL, StickR, ZL, ZR, A, B, X, Y, Up, Down, Left, Right })
      {
        // Both sides are shown for single Joy-Cons, and it is the same on both
        if (GameButtons::Read(config, Shooting, hold, Center) & b)
          center += (center.empty() ? "" : " or ") + std::string(b == StickL || b == StickR ? hold == Pair ? "a stick" : "the stick" : KeyName(b));
      }
      static const char *const menu = "Switch in the pause menu: Settings > Controls >";
      Way now = { "AIM WITH THE STICK", "The gyro and the mouse are quicker:", "see on the right." };
      if (source == SwitchAim::Gyro)
        now = { "AIM WITH THE GYRO", "Point it at the screen, like a Wii Remote.", center.empty() ? "" : "Aim off? Point at the middle, press " + center + "." };
      else if (source == SwitchAim::Mouse)
        now = { "AIM WITH THE MOUSE", "Stand the Joy-Con on its edge", "and slide it on a table." };
      Way other = { "PREFER MOUSE AIMING?", menu, "Player 1 aims with: mouse" };
      if (source == SwitchAim::Mouse)
        other = { "PREFER THE GYRO?", menu, "Player 1 aims with: gyro" };
      DrawWays(draw, now, other, p, q, s);
    }

    // For racing games: one Joy-Con is enough
    void DrawDriving(ImDrawList *draw, const Util::Config::Node &config, Phase phase, bool single, bool sideways, const ImVec2 &p, const ImVec2 &q, float s)
    {
      const bool side = config["SidewaysDriving"].ValueAsDefault<bool>(true);
      Way now, other;
      if (!single)
      {
        now = { "DRIVE WITH A PAIR", "Both Joy-Cons, or a Pro Controller.", "Steer with the left stick." };
        // The console's controller screen comes after loading
        const bool asks = phase == Phase::Loading && config["AskControllers"].ValueAsDefault<bool>(true);
        other = { side ? "ONE SIDEWAYS JOY-CON WORKS, TOO" : "ONE JOY-CON WORKS, TOO",
                  side ? "This game can be played with a sideways Joy-Con." : "This game can be played with a single Joy-Con.",
                  asks ? "On the next screen: press SL + SR on it." : "Pause menu > Change controllers: SL + SR on it." };
      }
      else
      {
        now = { sideways ? "DRIVE WITH A SIDEWAYS JOY-CON" : "DRIVE WITH ONE JOY-CON", sideways ? "Hold it sideways, with SL and SR up." : "Hold it upright.", "Steer with the stick." };
        // One of a pair because the settings say so, or really a single one
        const SwitchPads::View &view = SwitchPads::Get(SwitchPads::Get(0).connected ? 0 : 1);
        if (view.connected && view.shared)
          other = { "PREFER A PAIR?", "Switch in the pause menu: Settings > Controls >", "Joy-Cons: pair" };
        else
          other = { "PREFER A PAIR?", "Switch in the pause menu: Change controllers,", "then press L + R on both." };
      }
      if (phase == Phase::Guest)
        other = { "YOU DRIVE CABINET 2", "It runs on the other console, and is linked to", "cabinet 1. The pause menu is over there, too." };
      DrawWays(draw, now, other, p, q, s);
    }

    void Draw(const Util::Config::Node &config, const Game &game, Phase phase, int seconds, bool known)
    {
      using Themes::Colour;
      ImDrawList *draw = ImGui::GetForegroundDrawList();
      const ImVec2 size = ImGui::GetIO().DisplaySize;
      const float s = size.y / 720.0f, unit = ImGui::GetFontSize(), middle = size.x * 0.5f;
      const Group group = GameButtons::GroupOf(game);

      Themes::DrawBar(draw, ImVec2(0, 0), ImVec2(size.x, 96.0f * s), true);
      const float barTop = size.y - 64.0f * s;
      Themes::DrawBar(draw, ImVec2(0, barTop), size, false);
      const float wide = size.x - 48.0f * s;
      Line(draw, Side::Middle, middle, 34.0f * s, wide, unit * 1.5f, Themes::Get32(Colour::Text), game.title);
      Marked(draw, ImVec2(middle, 71.0f * s), wide, unit * 1.08f, Themes::Get32(Colour::Accent), Themes::Get32(Colour::Text), MeantFor(game));

      if (group != GroupCount)
      {
        const bool single = ShownHold(group, known) != Pair;
        const bool sideways = single && group != Shooting && (group != Driving || config["SidewaysDriving"].ValueAsDefault<bool>(true));
        // The target takes the place of the Joy-Cons. What the buttons do stays.
        const bool aimStep = phase == Phase::Ready && group == Shooting && s_step.Count() > 0;
        const float top = 108.0f * s, end = barTop - 40.0f * s, knee = 26.0f * s;
        // Gun and racing games have a box at the foot
        const bool box = group == Shooting || group == Driving;
        const float boxHeight = (sideways ? 74.0f : 82.0f) * s;
        const float bottom = box ? end - boxHeight - 6.0f * s : end;
        std::vector<Callout> all;
        Place places[2] = {};
        uint64_t uses[2] = {};
        const ImU32 dim = Themes::Get32(Colour::Dim);
        for (int i = 0; i < 2; i++)
        {
          const bool left = i == 0;
          const Hold hold = !single ? Pair : left ? LeftAlone : RightAlone;
          Place place = { left, sideways, 0, 0, 0 };
          if (sideways)
          {
            // One above the other
            place.size = (box ? 104.0f : 116.0f) * s;
            const float height = (bottom - top) * 0.5f;
            place.x = middle - kHeight * 0.5f * place.size;
            place.y = top + height * i + (height - place.size) * 0.5f;
            std::vector<Callout> one;
            const uint64_t used = AddCallouts(one, config, game, group, place, hold);
            ArrangeBoth(one, middle - 233.0f * s, middle + 233.0f * s,
                        top + height * i + 4.0f * s, top + height * (i + 1) - 4.0f * s, 34.0f * s, knee);
            DrawJoyCon(draw, place, used, false);
            DrawCallouts(draw, one, knee, s);
            DrawJoyCon(draw, place, used, true);
            Line(draw, Side::Middle, middle, place.y + place.size + 15.0f * s, 360.0f * s, unit * 0.8f, dim, left ? "Left Joy-Con, SL and SR up" : "Right Joy-Con, SL and SR up");
          }
          else
          {
            // Side by side
            place.size = (box ? 121.0f : 148.0f) * s;
            place.x = left ? middle - 34.0f * s - place.size : middle + 34.0f * s;
            place.y = top + 0.30f * place.size + ((bottom - top) - (kHeight + 0.30f) * place.size) * 0.5f;
            uses[i] = AddCallouts(all, config, game, group, place, hold);
            places[i] = place;
            if (!aimStep)
              DrawJoyCon(draw, place, uses[i], false);
          }
        }
        if (!sideways)
        {
          ArrangeBoth(all, middle - 280.0f * s, middle + 280.0f * s, top, bottom, (box ? 38.0f : 42.0f) * s, knee);
          DrawCallouts(draw, all, knee, s, !aimStep);
          for (int i = 0; i < 2 && !aimStep; i++)
            DrawJoyCon(draw, places[i], uses[i], true);
          if (aimStep)
            DrawAimStep(draw, ImVec2(middle, size.y * 0.5f), unit, s, float(s_clock), s_step, 504.0f * s, 1.0f);
        }

        const ImVec2 p(middle - 560.0f * s, end + 4.0f * s - boxHeight), q(middle + 560.0f * s, end + 4.0f * s);
        if (group == Shooting)
          DrawAiming(draw, config, single ? ShownHold(group, known) : Pair, p, q, s);
        else if (group == Driving)
          DrawDriving(draw, config, phase, single, sideways, p, q, s);
        Line(draw, Side::Middle, middle, end + 21.0f * s, wide, unit * 0.85f, dim,
             phase == Phase::Guest ? "Coin first, then start. The pause menu is on the other console." : PauseText(single));
      }

      const float y = (barTop + size.y) * 0.5f;
      if (phase == Phase::Guest)
        Line(draw, Side::Middle, middle, y, wide, unit, Themes::Get32(Colour::Text), "The game is loading on the other console");
      else if (phase == Phase::Loading)
      {
        const float width = Line(draw, Side::Middle, middle, y, wide * 0.7f, unit, Themes::Get32(Colour::Text), "Loading your game");
        for (int i = 0; i < 3; i++)
        {
          const float wave = 0.5f + 0.5f * std::sin(float(s_clock) * 5.0f - i * 0.9f);
          draw->AddCircleFilled(ImVec2(middle + width * 0.5f + (18.0f + i * 14.0f) * s, y + 2.0f * s), 4.0f * s, Themes::Get32(Colour::Accent, 0.25f + 0.75f * wave));
        }
      }
      else if (phase == Phase::Ready)
      {
        const bool aimed = group == Shooting && s_step.Count() > 0;
        const bool skip = aimed && s_step.Someone() && s_step.Waiting() >= 0;
        const std::string text = "Your game is ready. Continuing in " + std::to_string(seconds) + (seconds == 1 ? " second" : " seconds");
        const float light = 0.80f + 0.20f * std::sin(float(s_clock) * 4.5f), big = unit * 1.15f;
        const Hold held = ShownHold(group, true);
        const char *key = skip ? s_step.SkipKey() : aimed ? "" : held == LeftAlone ? "" : "A";
        // Shooting is explained above, in large letters
        const std::string start = skip ? s_step.SkipText() : aimed ? "" : "Start now";
        // The box is in the middle if there is room for the rest next to it.
        // If not, both go to the left, and get smaller when that is not enough.
        // Measured with the longest text: it must not move while it counts.
        const float gap = 28.0f * s, inside = 22.0f * s, fixed = 2.0f * inside + (start.empty() ? 0.0f : gap + Themes::KeyWidth(key) + 8.0f * s);
        const float boxText = std::max(Width(aimed ? "Your game is ready. Continuing in 10 seconds" : "Your game is ready. Continuing in 5 seconds", big), Width("Your game is ready. Continuing in 0 seconds", big)), startText = Width(start, unit);
        const float smaller = std::min((wide - fixed) / (boxText + startText), 1.0f);
        const float boxWidth = boxText * smaller + 2.0f * inside, rest = fixed - 2.0f * inside + startText * smaller;
        const float left = std::min(middle - boxWidth * 0.5f, size.x - 24.0f * s - rest - boxWidth);
        const ImVec2 p(left, y - 21.0f * s), q(left + boxWidth, y + 21.0f * s);
        draw->AddRectFilled(p, q, Themes::Get32(Colour::Accent, 0.16f + 0.18f * light), Themes::Rounding());
        draw->AddRect(p, q, Themes::Get32(Colour::Accent, light), Themes::Rounding(), 0, 1.6f * s);
        Line(draw, Side::Middle, (p.x + q.x) * 0.5f, y, boxWidth - 2.0f * inside, big * smaller, Themes::Get32(Colour::Text, light), text);
        if (!start.empty())
        {
          float x = q.x + gap;
          x += Hint(draw, x, y, key) + 8.0f * s;
          Line(draw, Side::Left, x, y, size.x - 24.0f * s - x + 1.0f, unit * smaller, Themes::Get32(Colour::Dim), start);
        }
      }
      else
      {
        const bool leftOne = ShownHold(group, true) == LeftAlone;
        float x = 28.0f * s;
        x += Hint(draw, x, y, leftOne ? "" : "B") + 8.0f * s;
        x += Line(draw, Side::Left, x, y, wide * 0.3f, unit, Themes::Get32(Colour::Dim), "Back") + 40.0f * s;
        Line(draw, Side::Right, size.x - 28.0f * s, y, size.x - 28.0f * s - x, unit, Themes::Get32(Colour::Dim), "To change the buttons: Settings, Buttons");
      }
    }

    // One picture, into the frame buffer that is bound
    void Render(const Util::Config::Node &config, int width, int height, const std::function<void()> &paint)
    {
      ImGuiContext *previous = ImGui::GetCurrentContext();
      ImGui::SetCurrentContext(s_ctx);
      ImGuiIO &io = ImGui::GetIO();
      io.DisplaySize = ImVec2(float(width), float(height));
      io.DeltaTime = 1.0f / 60.0f;
      s_clock = double(SDL_GetTicks64()) / 1000.0;
      const float scale = float(height) / 720.0f;
      ImGui::GetStyle().FontScaleMain = 1.5f * scale;
      Themes::Update(config, scale, true);
      ImGui_ImplOpenGL3_NewFrame();
      ImGui::NewFrame();
      Themes::DrawBackdrop();
      paint();
      ImGui::Render();
      glViewport(0, 0, width, height);
      ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
      ImGui::SetCurrentContext(previous);
    }

    void Show(const Util::Config::Node &config, const std::function<void()> &paint)
    {
      int width = 1280, height = 720;
      SDL_GL_GetDrawableSize(s_window, &width, &height);
      glBindFramebuffer(GL_FRAMEBUFFER, 0);
      Render(config, width, height, paint);
      SDL_GL_SwapWindow(s_window);
    }

    void Picture(Phase phase, int seconds, bool known)
    {
      if (s_ctx)
        Show(s_config, [&] { Draw(s_config, s_game, phase, seconds, known); });
    }

    bool Make(SDL_Window *window)
    {
      if (s_ctx)
        return true;
      if (!window)
        return false;
      ImGuiContext *previous = ImGui::GetCurrentContext();
      s_ctx = ImGui::CreateContext();
      ImGui::SetCurrentContext(s_ctx);
      ImGui::GetIO().IniFilename = nullptr;
      Themes::AddFont();
      ImGui::StyleColorsDark();
      if (!ImGui_ImplOpenGL3_Init("#version 410"))
      {
        ImGui::DestroyContext(s_ctx);
        s_ctx = nullptr;
        Themes::CloseFont();
        ImGui::SetCurrentContext(previous);
        return false;
      }
      ImGui::SetCurrentContext(previous);
      s_window = window;
      return true;
    }
  }

  void AddSettings(Util::Config::Node *config)
  {
    config->Set("ControlsScreen", true, "Controller");
  }

  std::string MeantFor(const Game &game)
  {
    const char *with = "a *pair* of Joy-Cons or a Pro Controller per player";
    switch (GameButtons::GroupOf(game))
    {
    case Shooting: with = "*separate* Joy-Cons, one per player"; break;
    case Fighting:
    case Soccer:   with = "*separate* Joy-Cons held sideways, one per player, or Pro Controllers"; break;
    case Truck:    with = "*separate* Joy-Cons held sideways, one per player"; break;
    default:       break;
    }
    return std::string("This game is meant to be played with ") + with;
  }

  void Open(SDL_Window *window, const Util::Config::Node &config, const Game &game)
  {
    if (s_ctx || !config["ControlsScreen"].ValueAsDefault<bool>(true) || !Make(window))
      return;
    s_game = game;
    s_config = config;
    Frame();
  }

  bool IsOpen()
  {
    return s_ctx != nullptr;
  }

  void Frame()
  {
    Picture(Phase::Loading, 0, false);
  }

  void During(const std::function<void()> &work)
  {
    if (!s_ctx)
    {
      work();
      return;
    }
    std::atomic<bool> done{ false };
    std::exception_ptr problem;
    std::thread thread([&] {
      SwitchPinCurrentThread(2);          // not where the pictures are drawn
      try { work(); }
      catch (...) { problem = std::current_exception(); }
      done = true;
    });
    while (!done)
    {
      Frame();
      SDL_Delay(12);
    }
    thread.join();
    if (problem)
      std::rethrow_exception(problem);
  }

  bool Ready(const Util::Config::Node &config, const Game &game, int seconds, const std::function<void()> &every,
             const std::function<void(int player, bool pressed)> &begin)
  {
    if (!s_ctx)
      return true;
    s_game = game;
    s_config = config;
    const Group group = GameButtons::GroupOf(game);
    const Uint64 from = SDL_GetTicks64();
    Uint64 shown = 0;                     // until then "P1 READY" is to be seen
    bool pressed = false, running = true, begun[SwitchPads::kPlayers] = {};
    const bool two = (game.inputs & (Game::INPUT_GUN2 | Game::INPUT_ANALOG_GUN2)) != 0;
    s_step = AimStep();
    SwitchPads::Update();                 // what is held now was not pressed here
    for (;;)
    {
      SDL_Event event;
      while (SDL_PollEvent(&event))
      {
        if (event.type == SDL_QUIT)
          running = false;
      }
      SwitchPads::Update();
      if (every)
        every();
      if (group == Shooting)
        s_step.Join(two);
      const bool aimed = s_step.Count() > 0;
      const Uint64 end = from + Uint64(aimed ? std::max(seconds, AimStep::kSeconds) : seconds) * 1000;
      for (int p = 0; p < SwitchPads::kPlayers; p++)
      {
        const SwitchPads::View &view = SwitchPads::Get(p);
        if (aimed)
        {
          // Everybody who aims with a gyro has to shoot, nobody else
          if (view.connected && s_step.joined[p] && (view.down & AimStep::ShotButtons(view.hold)))
          {
            if (begin)
              begin(p, true);             // where it points at this moment counts
            begun[p] = s_step.done[p] = true;
            shown = SDL_GetTicks64() + 500;
          }
          else if (view.connected && s_step.Someone() && (view.down & AimStep::SkipButtons(view.hold)))
            pressed = true;
          continue;
        }
        const uint64_t trigger = group == Shooting ? view.hold == Pair ? ZL | ZR : view.hold == LeftAlone ? ZL : ZR : 0;
        if (!view.connected || !(view.down & (trigger | (view.hold == LeftAlone ? Right | Down : A))))
          continue;
        pressed = true;
        if (begin && !begun[p])
          begin(p, true);               // where it points at this moment counts
        begun[p] = true;
      }
      const Uint64 now = SDL_GetTicks64();
      const bool over = pressed || (aimed && s_step.Waiting() < 0 && now >= shown) || now >= end;
      // The game must not see the button. It waits a second for that, no more.
      if (!running || over && (!SwitchPads::AnyHeld() || now >= end + 1000))
        break;
      Picture(Phase::Ready, now >= end ? 0 : int((end - now + 999) / 1000), true);
      SDL_Delay(12);
    }
    s_step.Log();
    for (int p = 0; begin && p < SwitchPads::kPlayers; p++)
    {
      if (!begun[p])
        begin(p, false);
    }
    return running;
  }

  void Close()
  {
    if (!s_ctx)
      return;
    ImGuiContext *previous = ImGui::GetCurrentContext();
    ImGuiContext *ctx = s_ctx;
    s_ctx = nullptr;
    ImGui::SetCurrentContext(ctx);
    ImGui_ImplOpenGL3_Shutdown();
    ImGui::DestroyContext(ctx);
    Themes::CloseFont();
    ImGui::SetCurrentContext(previous == ctx ? nullptr : previous);
    s_window = nullptr;
  }

  bool Picture(SDL_Window *window, const Util::Config::Node &config, const Game &game, Hold hold, int width, int height,
               std::vector<uint8_t> &pixels)
  {
    const bool open = s_ctx != nullptr;
    if (!Make(window))
      return false;
    GLuint texture = 0, target = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glBindTexture(GL_TEXTURE_2D, 0);
    glGenFramebuffers(1, &target);
    glBindFramebuffer(GL_FRAMEBUFFER, target);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
    const bool fine = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    if (fine)
    {
      s_guestHold = hold;
      Render(config, width, height, [&] { Draw(config, game, Phase::Guest, 0, true); });
      s_guestHold = -1;
      pixels.resize(size_t(width) * height * 4);
      glPixelStorei(GL_PACK_ALIGNMENT, 4);
      glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDeleteFramebuffers(1, &target);
    glDeleteTextures(1, &texture);
    if (!open)
      Close();
    return fine;
  }

  void Canvas(SDL_Window *window, const Util::Config::Node &config, const std::function<void(ImDrawList *, const ImVec2 &, float)> &paint)
  {
    if (!Make(window))
      return;
    Show(config, [&] {
      const ImVec2 size = ImGui::GetIO().DisplaySize;
      paint(ImGui::GetForegroundDrawList(), size, size.y / 720.0f);
    });
  }

  float DrawLine(ImDrawList *draw, int at, float x, float middle, float room, float size, ImU32 colour, const std::string &text)
  {
    return Line(draw, at < 0 ? Side::Left : at > 0 ? Side::Right : Side::Middle, x, middle, room, size, colour, text);
  }

  float DrawText(ImDrawList *draw, const ImVec2 &from, float width, float height, float size, ImU32 colour, const std::string &text)
  {
    ImVec2 area;
    for (;; size *= 0.94f)
    {
      area = ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, width, text.c_str());
      if ((area.x <= width && area.y <= height) || size < 6.0f)
        break;
    }
    draw->AddText(ImGui::GetFont(), size, from, colour, text.c_str(), nullptr, width);
    Stands(from, ImVec2(from.x + area.x, from.y + area.y), text);
    return area.y;
  }

  float DrawHint(ImDrawList *draw, float x, float middle, const char *key)
  {
    return Hint(draw, x, middle, key);
  }

  void AimStep::Join(bool secondPlayer)
  {
    for (int p = 0; p < kPlayers; p++)
    {
      const SwitchPads::View &view = SwitchPads::Get(p);
      joined[p] = view.connected && (p == 0 || secondPlayer) && SwitchAim::NeedsTarget(p);
      hold[p] = view.hold;
      remote[p] = SwitchAim::LikeRemote(p);
      const int source = SwitchAim::Source(p);
      without[p] = !view.connected || (p != 0 && !secondPlayer) || source == SwitchAim::Gyro ? nullptr : source == SwitchAim::Mouse ? "mouse" : "stick";
    }
  }

  int AimStep::Waiting() const
  {
    for (int p = 0; p < kPlayers; p++)
    {
      if (joined[p] && !done[p])
        return p;
    }
    return -1;
  }

  uint64_t AimStep::ShotButtons(Hold hold)
  {
    return hold == LeftAlone ? ZL | L | Right : hold == RightAlone ? ZR | R | A : ZL | ZR | L | R | A;
  }

  uint64_t AimStep::SkipButtons(Hold hold)
  {
    return hold == LeftAlone ? Down : B;
  }

  const char *AimStep::SkipKey() const
  {
    return hold[Waiting() == 0 ? 1 : 0] == LeftAlone ? "Down" : "B";
  }

  std::string AimStep::SkipText() const
  {
    return "Start without player " + std::to_string(Waiting() + 1);
  }

  void AimStep::Log() const
  {
    for (int p = 0; p < kPlayers; p++)
    {
      if (joined[p])
        InfoLog("Target: player %d %s", p + 1, done[p] ? "is ready" : "did not shoot at it");
      else if (without[p])
        InfoLog("Target: not for player %d, who aims with the %s", p + 1, without[p]);
    }
  }

  void DrawAimStep(ImDrawList *draw, const ImVec2 &target, float unit, float s, float time, const AimStep &step, float boxes, float boxScale)
  {
    using Themes::Colour;
    const float x = target.x, y = target.y, room = 470.0f * s;
    const int waiting = step.Waiting(), count = step.Count();
    const ImU32 text = Themes::Get32(Colour::Text), dim = Themes::Get32(Colour::Dim);
    const ImU32 green = IM_COL32(38, 158, 78, 255), white = IM_COL32(255, 255, 255, 255);

    const ImVec2 p(x - 250.0f * s, y - 250.0f * s), q(x + 250.0f * s, y + 166.0f * s);
    draw->AddRectFilled(p, q, Themes::Get32(Colour::Solid, 0.93f), Themes::Rounding());
    draw->AddRect(p, q, waiting < 0 ? green : Themes::Get32(Colour::Accent), Themes::Rounding(), 0, 2.0f * s);

    // What to do
    const auto title = [&](const std::string &line, ImU32 colour) {
      const float size = Fit(line, unit * 1.8f, room), width = Width(line, size) + size * 0.055f;
      const ImVec2 at(x - width * 0.5f, y - 222.0f * s - size * 0.5f);
      Bold(draw, at, size, colour, line.c_str());
      Stands(at, ImVec2(at.x + width, at.y + size), line);
    };
    if (waiting < 0)
      title("READY!", Themes::Get32(Colour::Good));
    else
    {
      const bool one = count == 2 && step.Someone();        // only that one is left
      title(one ? "PLAYER " + std::to_string(waiting + 1) + ": POINT AND SHOOT" : "POINT AND SHOOT", Themes::Get32(Colour::Accent));
      bool remote = true, pair = false;
      for (int i = 0; i < AimStep::kPlayers; i++)
      {
        remote &= !step.joined[i] || step.done[i] || step.remote[i];
        pair |= step.joined[i] && !step.done[i] && step.hold[i] == Pair;
      }
      // Of a pair, the right one aims
      Line(draw, Side::Middle, x, y - 183.0f * s, room, unit * 1.12f, text,
           !remote ? "Aim the controller at the target, the way you play" :
           pair && count == 1 ? "Point the right Joy-Con at the target, like a TV remote" : "Point the Joy-Con at the target, like a TV remote");

      // Which button
      struct Part { std::string text; bool key; };
      std::vector<Part> parts;
      const auto trigger = [&](int i) { return std::string(step.hold[i] == LeftAlone ? "ZL" : "ZR"); };
      if (count == 2 && !one && trigger(0) != trigger(1))
        parts = { { "Then press", false }, { trigger(0), true }, { "(P1) or", false }, { trigger(1), true }, { "(P2)", false } };
      else
        parts = { { "Then press", false }, { trigger(waiting), true } };
      const float gap = 9.0f * s;
      float whole = -gap;
      for (const Part &part : parts)
        whole += gap + (part.key ? Themes::KeyWidth(part.text.c_str()) : Width(part.text, unit * 1.12f));
      float at = x - whole * 0.5f;
      for (const Part &part : parts)
        at += gap + (part.key ? Hint(draw, at, y - 149.0f * s, part.text.c_str())
                              : Line(draw, Side::Left, at, y - 149.0f * s, room, unit * 1.12f, text, part.text));
      const int other = step.without[0] ? 0 : step.without[1] ? 1 : -1;
      if (other >= 0)
        Line(draw, Side::Middle, x, y - 113.0f * s, room, unit * 0.92f, text,
             "Player " + std::to_string(other + 1) + " aims with the " + step.without[other] + ". To change it: Settings, Controls.");
      else
        Line(draw, Side::Middle, x, y - 113.0f * s, room, unit * 0.92f, dim, "No pointer to line up. Just aim and shoot.");
    }

    // The target. A ring that closes in on it draws the eye there.
    const float beat = waiting < 0 ? 1.0f : 1.0f + 0.04f * std::sin(time * 6.0f), radius = 46.0f * s;
    const ImU32 rings = waiting < 0 ? green : IM_COL32(235, 52, 52, 255);
    if (waiting >= 0)
    {
      const float part = time * 0.8f - std::floor(time * 0.8f);
      draw->AddCircle(target, radius * (1.75f - 0.75f * part), Themes::Get32(Colour::Accent, 0.75f * part), 64, 2.5f * s);
    }
    draw->AddCircleFilled(target, radius * 1.08f * beat, IM_COL32(0, 0, 0, 190), 64);
    draw->AddCircleFilled(target, radius * beat, rings, 64);
    draw->AddCircleFilled(target, radius * 0.72f * beat, white, 64);
    draw->AddCircleFilled(target, radius * 0.45f * beat, rings, 64);
    draw->AddCircleFilled(target, radius * 0.18f * beat, white, 48);

    // The Joy-Cons that point at it, and the boxes: who has shot
    const float box = 130.0f * s * boxScale, high = 30.0f * s * boxScale;
    const bool both = (step.joined[0] || step.without[0]) && (step.joined[1] || step.without[1]);
    for (int i = 0; i < AimStep::kPlayers; i++)
    {
      if (!step.joined[i] && !step.without[i])
        continue;
      const float side = !both ? 0.0f : i == 0 ? -1.0f : 1.0f;
      const float from = x + (count == 1 ? 0.0f : side) * 78.0f * s;
      if (step.joined[i] && step.remote[i])
      {
        const Place place = { step.hold[i] == LeftAlone, false, from - 9.0f * s, y + 77.0f * s, 18.0f * s };
        const ImVec2 tip(from, place.y - 9.0f * s);
        const float dx = target.x - tip.x, dy = target.y - tip.y, length = std::hypot(dx, dy), reach = length - radius * 1.2f;
        const float step1 = 9.0f * s, dash = 5.0f * s;
        for (float d = step1 * (time * 2.0f - std::floor(time * 2.0f)); d + dash < reach; d += step1)
          draw->AddLine(ImVec2(tip.x + dx * d / length, tip.y + dy * d / length), ImVec2(tip.x + dx * (d + dash) / length, tip.y + dy * (d + dash) / length),
                        step.done[i] ? green : Themes::Get32(Colour::Accent), 2.5f * s);
        DrawJoyCon(draw, place, place.left ? ZL : ZR, false);
      }
      const ImVec2 a(x + side * (box * 0.5f + 8.0f * s) - box * 0.5f, boxes - high * 0.5f), b(a.x + box, a.y + high);
      const std::string label = "P" + std::to_string(i + 1) + (step.joined[i] ? " READY" : step.without[i][0] == 'm' ? " MOUSE" : " STICK");
      const float size = Fit(label, unit * 0.85f * boxScale, box - 16.0f * s), corner = std::min(Themes::Rounding(), high * 0.5f);
      draw->AddRectFilled(a, b, step.done[i] ? green : Themes::Get32(Colour::Solid, 0.93f), corner);
      draw->AddRect(a, b, step.done[i] ? white : dim, corner, 0, 1.6f * s);
      Line(draw, Side::Middle, (a.x + b.x) * 0.5f, boxes, box - 12.0f * s, size, step.done[i] ? white : dim, label);
    }
  }

  void DrawAimFoot(ImDrawList *draw, float middle, float y, float unit, float s, const AimStep &step, int seconds)
  {
    using Themes::Colour;
    const int waiting = step.Waiting();
    if (waiting < 0)
      return;
    const float room = 470.0f * s;
    // Over the game's picture, so it brings its own backdrop
    const std::string text = "The game goes on in " + std::to_string(seconds);
    const auto behind = [&](float width, float at) {
      draw->AddRectFilled(ImVec2(middle - width * 0.5f - 14.0f * s, at - unit * 0.75f), ImVec2(middle + width * 0.5f + 14.0f * s, at + unit * 0.75f),
                          Themes::Get32(Colour::Solid, 0.93f), Themes::Rounding());
    };
    behind(std::min(Width(text, unit), room), y);
    Line(draw, Side::Middle, middle, y, room, unit, Themes::Get32(Colour::Text), text);
    if (step.Someone())
    {
      const float below = y + unit * 1.8f, key = Themes::KeyWidth(step.SkipKey()), gap = 8.0f * s;
      const std::string skip = step.SkipText();
      const float whole = key + gap + std::min(Width(skip, unit), room - key - gap);
      behind(whole, below);
      Hint(draw, middle - whole * 0.5f, below, step.SkipKey());
      Line(draw, Side::Left, middle - whole * 0.5f + key + gap, below, room - key - gap, unit, Themes::Get32(Colour::Text), skip);
    }
  }

  void DrawInMenu(const Util::Config::Node &config, const Game &game)
  {
    s_clock = double(SDL_GetTicks64()) / 1000.0;
    Themes::DrawBackdrop();
    Draw(config, game, Phase::Menu, 0, true);
  }
}

#endif // __SWITCH2__
