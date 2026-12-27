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
 * Themes.cpp
 *
 * Model3NX2 (December 2026). See Themes.h. The looks, the accents and their
 * values come from romM2NX by porkchopkiller (GPL version 3).
 */

#ifdef __SWITCH2__

#include "Themes.h"
#include "Rows.h"
#include <switch.h>
#include <algorithm>
#include <cmath>

namespace Themes
{
  namespace
  {
    enum class Effect { Flat, Lines, Grid, Dots };
    enum class Selected { Fill, Glass, Block };

    struct Look
    {
      const char *name, *about;
      float from[3], to[3];                       // backdrop, from the upper left to the lower right
      float panel[4], bar[4], line[4];
      float text[3], dim[3], accent[3];
      float corner, outline, shadow;
      Effect effect;
      Selected selected;
      bool cover;                                 // takes its colours from the cover
      float three[3];                             // the 3 of the logo
      Three shape;
    };

    // The settings have the number of the look and of the accent: only add to
    // the end
    const Look kLooks[] = {
      { "RomM", "The familiar dark look, tidied up",
        {0.075f,0.082f,0.102f}, {0.055f,0.058f,0.078f}, {0.12f,0.13f,0.16f,1}, {0.10f,0.108f,0.135f,1}, {1,1,1,0.05f},
        {0.92f,0.93f,0.96f}, {0.55f,0.58f,0.66f}, {0.47f,0.40f,0.92f}, 10, 1, 0, Effect::Flat, Selected::Fill, false, {0.95f,0.29f,0.23f}, Three::Plain },
      { "Cover Colors", "The whole menu takes its colors from the cover of the selected game",
        {0.10f,0.10f,0.13f}, {0.03f,0.03f,0.05f}, {1,1,1,0.08f}, {0,0,0,0.30f}, {1,1,1,0.10f},
        {0.97f,0.97f,0.98f}, {0.72f,0.73f,0.77f}, {0.60f,0.62f,0.70f}, 14, 1, 0, Effect::Flat, Selected::Fill, true, {0.97f,0.97f,0.98f}, Three::Plain },
      { "Acrylic", "Frosted panels over deep blue",
        {0.05f,0.09f,0.22f}, {0.16f,0.09f,0.33f}, {1,1,1,0.09f}, {0.04f,0.06f,0.16f,0.45f}, {1,1,1,0.16f},
        {0.97f,0.98f,1}, {0.68f,0.74f,0.88f}, {0.45f,0.82f,1}, 16, 1, 0, Effect::Flat, Selected::Glass, false, {1,0.77f,0.42f}, Three::Plain },
      { "Brutal", "Thick outlines, hard shadows, no apologies",
        {0.98f,0.83f,0.26f}, {0.98f,0.83f,0.26f}, {1,0.98f,0.92f,1}, {1,0.98f,0.92f,1}, {0.05f,0.05f,0.05f,1},
        {0.05f,0.05f,0.05f}, {0.30f,0.28f,0.24f}, {1,0.38f,0.32f}, 0, 3, 5, Effect::Dots, Selected::Block, false, {0.12f,0.36f,1}, Three::Shadow },
      { "Midnight", "True black for the screen's best contrast",
        {0,0,0}, {0,0,0}, {0.065f,0.065f,0.075f,1}, {0,0,0,1}, {1,1,1,0.09f},
        {0.95f,0.95f,0.97f}, {0.52f,0.53f,0.58f}, {0.36f,0.60f,1}, 12, 1, 0, Effect::Flat, Selected::Fill, false, {1,0.27f,0.23f}, Three::Plain },
      { "Daylight", "Light and airy",
        {0.955f,0.96f,0.975f}, {0.90f,0.915f,0.945f}, {1,1,1,1}, {1,1,1,0.92f}, {0.10f,0.13f,0.22f,0.13f},
        {0.11f,0.13f,0.19f}, {0.40f,0.43f,0.52f}, {0.27f,0.36f,0.90f}, 12, 1, 0, Effect::Flat, Selected::Fill, false, {0.85f,0.14f,0.11f}, Three::Plain },
      { "Synthwave", "Neon over a sunset grid",
        {0.09f,0.03f,0.20f}, {0.33f,0.06f,0.32f}, {0.12f,0.04f,0.24f,0.80f}, {0.07f,0.02f,0.16f,0.88f}, {0.98f,0.30f,0.78f,0.45f},
        {0.98f,0.94f,1}, {0.72f,0.58f,0.85f}, {1,0.33f,0.74f}, 6, 1.5f, 0, Effect::Grid, Selected::Fill, false, {0.24f,0.89f,1}, Three::Plain },
      { "Terminal", "Green phosphor and scanlines",
        {0.01f,0.05f,0.03f}, {0,0.02f,0.012f}, {0.02f,0.10f,0.055f,0.85f}, {0.01f,0.06f,0.032f,1}, {0.25f,0.95f,0.50f,0.30f},
        {0.56f,1,0.70f}, {0.28f,0.66f,0.40f}, {0.32f,0.98f,0.54f}, 2, 1, 0, Effect::Lines, Selected::Fill, false, {0.82f,1,0.87f}, Three::Pixels },
      { "Pocket", "Four shades of a certain grey handheld",
        {0.61f,0.68f,0.27f}, {0.55f,0.62f,0.22f}, {0.68f,0.75f,0.34f,1}, {0.50f,0.57f,0.19f,1}, {0.09f,0.20f,0.09f,1},
        {0.06f,0.16f,0.06f}, {0.17f,0.32f,0.13f}, {0.10f,0.24f,0.10f}, 3, 2, 0, Effect::Dots, Selected::Fill, false, {0.86f,0.92f,0.52f}, Three::Pixels },
    };
    constexpr int kLookCount = int(sizeof(kLooks) / sizeof(kLooks[0]));

    struct Accent { const char *name; float colour[3]; };
    const Accent kAccents[] = {
      { "Purple",  {0.47f,0.40f,0.92f} }, { "Blue",     {0.20f,0.55f,0.95f} }, { "Red",     {0.90f,0.33f,0.42f} },
      { "Green",   {0.24f,0.74f,0.55f} }, { "Orange",   {0.95f,0.60f,0.20f} }, { "Teal",    {0.10f,0.66f,0.66f} },
      { "Pink",    {0.93f,0.42f,0.71f} }, { "Yellow",   {0.96f,0.82f,0.25f} }, { "Cyan",    {0.30f,0.80f,0.95f} },
      { "Indigo",  {0.33f,0.30f,0.75f} }, { "Lime",     {0.62f,0.85f,0.25f} }, { "Crimson", {0.75f,0.12f,0.24f} },
      { "Gold",    {0.85f,0.65f,0.13f} }, { "Slate",    {0.45f,0.52f,0.60f} }, { "White",   {0.92f,0.92f,0.95f} },
      { "Coral",   {0.98f,0.45f,0.36f} }, { "Mint",     {0.45f,0.95f,0.72f} }, { "Lavender",{0.72f,0.58f,0.98f} },
      { "Magenta", {0.98f,0.20f,0.60f} }, { "Cocoa",    {0.60f,0.40f,0.28f} },
    };
    constexpr int kAccentCount = int(sizeof(kAccents) / sizeof(kAccents[0]));

    int s_look = 0;
    int s_accent = 0;                             // 0: the look's own, then kAccents
    float s_from[3], s_to[3], s_accentNow[3];     // on the screen now
    float s_onAccent[3] = { 1, 1, 1 };
    float s_tint[3] = {};
    bool s_haveTint = false;
    float s_scale = 1.0f;
    int s_fontUsers = 0;                          // ImGui contexts; the memory is the system's
    bool s_fontOpen = false;

    float Light(const float *c) { return 0.299f * c[0] + 0.587f * c[1] + 0.114f * c[2]; }
    const float *AccentOf(const Look &look) { return s_accent > 0 ? kAccents[s_accent - 1].colour : look.accent; }
    ImVec4 V(const float *c, float a = 1.0f) { return ImVec4(c[0], c[1], c[2], a); }
    ImVec4 V4(const float *c) { return ImVec4(c[0], c[1], c[2], c[3]); }
    ImVec4 Mix(const ImVec4 &a, const ImVec4 &b, float t)
    {
      return ImVec4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t);
    }
    // What a panel comes to on the backdrop, for things that must hide what is behind
    ImVec4 Solid(const float *over)
    {
      const ImVec4 under = Mix(V(s_from), V(s_to), 0.5f);
      ImVec4 c = Mix(under, ImVec4(over[0], over[1], over[2], 1.0f), over[3]);
      c.w = 1.0f;
      return c;
    }

    void SetStyle(const Look &look)
    {
      ImGuiStyle &style = ImGui::GetStyle();
      const float corner = look.corner * s_scale;
      const float outline = std::max(look.outline * s_scale, 1.0f);
      style.WindowRounding = style.ChildRounding = style.PopupRounding = corner;
      style.FrameRounding = style.GrabRounding = std::min(corner, 8.0f * s_scale);
      style.ScrollbarRounding = std::min(corner, 6.0f * s_scale);
      style.WindowBorderSize = style.ChildBorderSize = style.PopupBorderSize = outline;
      style.FrameBorderSize = look.outline >= 1.5f ? std::max(outline * 0.6f, 1.0f) : 0.0f;
      style.ScrollbarSize = 12.0f * s_scale;

      const ImVec4 text = V(look.text), dim = V(look.dim), accent = V(s_accentNow), none(0, 0, 0, 0);
      const ImVec4 solid = Solid(look.panel);
      // Mixed from the panel, so that the normal text can be read on all of them
      const ImVec4 frame = Mix(solid, text, 0.10f), over = Mix(frame, accent, 0.30f), pressed = Mix(frame, accent, 0.45f);
      ImVec4 *c = style.Colors;
      c[ImGuiCol_Text] = text;
      c[ImGuiCol_TextDisabled] = dim;
      c[ImGuiCol_WindowBg] = solid;
      c[ImGuiCol_ChildBg] = none;
      c[ImGuiCol_PopupBg] = solid;
      c[ImGuiCol_Border] = V4(look.line);
      c[ImGuiCol_BorderShadow] = none;
      c[ImGuiCol_FrameBg] = c[ImGuiCol_Button] = frame;
      c[ImGuiCol_FrameBgHovered] = c[ImGuiCol_ButtonHovered] = over;
      c[ImGuiCol_FrameBgActive] = c[ImGuiCol_ButtonActive] = pressed;
      c[ImGuiCol_Header] = c[ImGuiCol_HeaderHovered] = over;
      c[ImGuiCol_HeaderActive] = pressed;
      c[ImGuiCol_TitleBg] = c[ImGuiCol_TitleBgCollapsed] = Solid(look.bar);
      c[ImGuiCol_TitleBgActive] = Mix(Solid(look.bar), accent, 0.35f);
      c[ImGuiCol_ScrollbarBg] = none;
      c[ImGuiCol_ScrollbarGrab] = Mix(solid, dim, 0.55f);
      c[ImGuiCol_ScrollbarGrabHovered] = c[ImGuiCol_ScrollbarGrabActive] = dim;
      c[ImGuiCol_CheckMark] = c[ImGuiCol_SliderGrab] = accent;
      c[ImGuiCol_SliderGrabActive] = Mix(accent, text, 0.3f);
      c[ImGuiCol_Separator] = Mix(solid, dim, 0.45f);
      c[ImGuiCol_PlotHistogram] = accent;
      c[ImGuiCol_TableHeaderBg] = frame;
      c[ImGuiCol_TableBorderStrong] = c[ImGuiCol_TableBorderLight] = V4(look.line);
      c[ImGuiCol_TableRowBg] = none;
      c[ImGuiCol_TableRowBgAlt] = ImVec4(text.x, text.y, text.z, 0.04f);
      c[ImGuiCol_TextSelectedBg] = pressed;
      // An accent that looks like the panel would hide the cursor
      const float apart = std::fabs(Light(s_accentNow) - Light(&solid.x));
      c[ImGuiCol_NavCursor] = apart < 0.12f ? Mix(accent, text, 0.6f) : accent;
      c[ImGuiCol_ModalWindowDimBg] = c[ImGuiCol_NavWindowingDimBg] = ImVec4(0, 0, 0, 0.55f);
    }

    // The set of colours of a look, for the one that is not on the screen, too
    void Targets(const Look &look, float (&from)[3], float (&to)[3], float (&accent)[3])
    {
      for (int i = 0; i < 3; i++)
      {
        from[i] = look.from[i];
        to[i] = look.to[i];
        accent[i] = AccentOf(look)[i];
      }
      if (!look.cover || !s_haveTint)
        return;
      const float most = std::max({ s_tint[0], s_tint[1], s_tint[2], 0.05f });
      for (int i = 0; i < 3; i++)
      {
        const float v = s_tint[i] / most;
        from[i] = v * 0.34f + 0.02f;
        to[i] = v * 0.09f + 0.01f;
        if (s_accent == 0)
          accent[i] = std::min(1.0f, v * 0.80f + 0.14f);
      }
    }

    ImU32 U(const ImVec4 &c, float alpha = 1.0f)
    {
      return ImGui::ColorConvertFloat4ToU32(ImVec4(c.x, c.y, c.z, c.w * alpha));
    }

    void DrawGrid(ImDrawList *draw, const ImVec2 &size)
    {
      const float horizon = size.y * 0.62f;
      const float unit = size.y / 720.0f;
      // The sun, in stripes
      const ImVec2 middle(size.x * 0.5f, horizon);
      const float radius = 150.0f * unit;
      for (float y = middle.y - radius; y < middle.y; y += 2.0f * unit)
      {
        const float above = middle.y - y;
        if (above < radius * 0.57f && std::fmod(above, 22.0f * unit) < 6.0f * unit)
          continue;
        const float half = std::sqrt(std::max(radius * radius - above * above, 0.0f));
        const float t = 1.0f - above / radius;
        draw->AddRectFilled(ImVec2(middle.x - half, y), ImVec2(middle.x + half, y + 2.0f * unit),
                            ImGui::ColorConvertFloat4ToU32(ImVec4(1.0f - 0.05f * t, 0.75f - 0.55f * t, 0.30f + 0.25f * t, 0.28f)));
      }
      // The floor: lines that meet at the horizon, and others that come closer
      const auto colour = [&](float y) {
        const float t = std::clamp((y - horizon) / (size.y - horizon), 0.0f, 1.0f);
        return ImGui::ColorConvertFloat4ToU32(ImVec4(0.85f, 0.18f, 0.70f, t * t * (3.0f - 2.0f * t) * 0.55f));
      };
      const auto depth = [&](float y) { return 1.0f / ((y - horizon) / size.y + 0.02f); };
      constexpr int kParts = 6;
      for (int k = -28; k < 28; k++)
      {
        for (int part = 0; part < kParts; part++)
        {
          const float y0 = horizon + (size.y - horizon) * part / kParts, y1 = horizon + (size.y - horizon) * (part + 1) / kParts;
          const float x0 = (0.5f + (k + 0.5f) / (depth(y0) * 1.6f)) * size.x, x1 = (0.5f + (k + 0.5f) / (depth(y1) * 1.6f)) * size.x;
          if ((x0 < 0.0f && x1 < 0.0f) || (x0 > size.x && x1 > size.x))
            continue;
          draw->AddLine(ImVec2(x0, y0), ImVec2(x1, y1), colour((y0 + y1) * 0.5f), 1.5f * unit);
        }
      }
      const float moved = float(std::fmod(ImGui::GetTime() * 0.12, 1.0));
      for (int k = 0; k < 30; k++)
      {
        const float z = (k + 1.5f - moved) / 0.55f;
        const float y = horizon + (1.0f / z - 0.02f) * size.y;
        if (y > horizon && y < size.y)
          draw->AddLine(ImVec2(0.0f, y), ImVec2(size.x, y), colour(y), 1.5f * unit);
      }
    }

    // How well one colour can be read on another: 1 (not at all) to 21
    float Contrast(const ImVec4 &a, const ImVec4 &b)
    {
      const auto light = [](const ImVec4 &c) {
        const auto linear = [](float v) { return v <= 0.04045f ? v / 12.92f : std::pow((v + 0.055f) / 1.055f, 2.4f); };
        return 0.2126f * linear(c.x) + 0.7152f * linear(c.y) + 0.0722f * linear(c.z);
      };
      const float x = light(a), y = light(b);
      return (std::max(x, y) + 0.05f) / (std::min(x, y) + 0.05f);
    }

    // Moved towards the colour of the text as far as it takes
    ImVec4 Readable(const ImVec4 &colour, const ImVec4 &text, const ImVec4 &behind, float least)
    {
      for (float t = 0.0f; t < 1.0f; t += 0.05f)
      {
        const ImVec4 c = Mix(colour, text, t);
        if (Contrast(c, behind) >= least)
          return c;
      }
      return text;
    }

    void Store(Util::Config::Node &config, const char *key, int value)
    {
      Util::Config::Node &node = config.Get(key);
      const auto range = node.GetValue() ? node.GetValue()->GetValueRange() : nullptr;
      node.SetValue(value);
      if (range)
        node.GetValue()->SetValueRange(range);
    }
  }

  void AddSettings(Util::Config::Node *config)
  {
    config->Set("MenuLook", 0, "Themes", 0, kLookCount - 1);
    config->Set("MenuAccent", 0, "Themes", 0, kAccentCount);
  }

  void AddFont()
  {
    ImFontAtlas *fonts = ImGui::GetIO().Fonts;
    s_fontUsers++;
    if (!s_fontOpen)
      s_fontOpen = R_SUCCEEDED(plInitialize(PlServiceType_User));
    PlFontData data = {};
    if (s_fontOpen && R_SUCCEEDED(plGetSharedFontByType(&data, PlSharedFontType_Standard)) && data.address && data.size)
    {
      ImFontConfig config;
      config.FontDataOwnedByAtlas = false;        // it is the system's
      if (fonts->AddFontFromMemoryTTF(data.address, int(data.size), 14.0f, &config))
        return;
    }
    fonts->AddFontDefaultVector();
  }

  void CloseFont()
  {
    if (s_fontUsers == 0 || --s_fontUsers > 0)
      return;
    if (s_fontOpen)
      plExit();
    s_fontOpen = false;
  }

  void Update(const Util::Config::Node &config, float scale, bool atOnce)
  {
    const auto number = [&config](const char *key, int most) {
      const int value = config[key].ValueAsDefault<int>(0);
      return value < 0 || value > most ? 0 : value;
    };
    s_look = number("MenuLook", kLookCount - 1);
    s_accent = number("MenuAccent", kAccentCount);
    s_scale = scale;
    const Look &look = kLooks[s_look];

    static bool s_first = true;
    float from[3], to[3], accent[3];
    Targets(look, from, to, accent);
    const float step = s_first || atOnce ? 1.0f : 0.14f;
    s_first = false;
    for (int i = 0; i < 3; i++)
    {
      s_from[i] += (from[i] - s_from[i]) * step;
      s_to[i] += (to[i] - s_to[i]) * step;
      s_accentNow[i] += (accent[i] - s_accentNow[i]) * step;
    }
    const bool dark = look.selected == Selected::Block || Light(s_accentNow) > 0.56f;
    for (int i = 0; i < 3; i++)
      s_onAccent[i] = look.selected == Selected::Glass ? look.text[i] : dark ? 0.05f + 0.01f * i : 1.0f;
    SetStyle(look);
  }

  void Tint(float r, float g, float b)
  {
    if (r + g + b <= 0.02f)
      return;
    s_tint[0] = r;
    s_tint[1] = g;
    s_tint[2] = b;
    s_haveTint = true;
  }

  void DrawBackdrop()
  {
    const Look &look = kLooks[s_look];
    ImDrawList *draw = ImGui::GetBackgroundDrawList();
    const ImVec2 size = ImGui::GetIO().DisplaySize;
    const ImVec4 from = V(s_from), to = V(s_to);
    draw->AddRectFilledMultiColor(ImVec2(0, 0), size, U(from), U(Mix(from, to, 0.35f)), U(to), U(Mix(from, to, 0.75f)));
    const float unit = size.y / 720.0f;
    if (look.effect == Effect::Lines)
    {
      for (float y = 0.0f; y < size.y; y += 4.0f * unit)
        draw->AddRectFilled(ImVec2(0, y), ImVec2(size.x, y + 2.0f * unit), IM_COL32(0, 0, 0, 60));
    }
    else if (look.effect == Effect::Dots)
    {
      const float step = 22.0f * unit, half = 1.8f * unit;
      for (float y = step * 0.5f; y < size.y; y += step)
      {
        for (float x = step * 0.5f; x < size.x; x += step)
          draw->AddRectFilled(ImVec2(x - half, y - half), ImVec2(x + half, y + half), IM_COL32(0, 0, 0, 28));
      }
    }
    else if (look.effect == Effect::Grid)
      DrawGrid(draw, size);
  }

  ImVec4 Get(Colour colour)
  {
    const Look &look = kLooks[s_look];
    // On a light panel the signal colours have to be darker
    const float shade = Light(look.text) < 0.5f ? 0.62f : 1.0f;
    switch (colour)
    {
    case Colour::Text:      return V(look.text);
    case Colour::Dim:       return V(look.dim);
    case Colour::Accent:    return V(s_accentNow);
    case Colour::OnAccent:  return V(s_onAccent);
    case Colour::Panel:     return V4(look.panel);
    case Colour::Solid:
    {
      const ImVec4 panel = V4(look.panel), under = Mix(V(s_from), V(s_to), 0.4f);
      const float a = panel.w;
      return ImVec4(under.x + (panel.x - under.x) * a, under.y + (panel.y - under.y) * a, under.z + (panel.z - under.z) * a, 1.0f);
    }
    case Colour::Bar:       return V4(look.bar);
    case Colour::Line:      return V4(look.line);
    case Colour::Good:      return ImVec4(0.45f * shade * shade, 0.88f * shade, 0.52f * shade * shade, 1.0f);
    case Colour::Warn:      return ImVec4(1.0f * shade, 0.80f * shade * shade, 0.35f * shade * shade, 1.0f);
    case Colour::Bad:       return ImVec4(1.0f * std::max(shade, 0.75f), 0.50f * shade * shade, 0.42f * shade * shade, 1.0f);
    }
    return V(look.text);
  }

  ImU32 Get32(Colour colour, float alpha)
  {
    return U(Get(colour), alpha);
  }

  LogoColours Logo()
  {
    const Look &look = kLooks[s_look];
    const ImVec4 text = V(look.text);
    // The bar where the logo is, with the upper left of the backdrop behind it
    const ImVec4 bar = Mix(V(s_from), ImVec4(look.bar[0], look.bar[1], look.bar[2], 1.0f), look.bar[3]);
    LogoColours logo;
    logo.shape = look.shape;
    logo.letters = Readable(V(s_accentNow), text, bar, 3.0f);
    // An accent can be the very colour of the 3: another one then
    static const float red[3] = { 0.90f, 0.22f, 0.18f };
    for (const float *c : { look.three, look.text, red })
    {
      logo.three = Readable(V(c), text, bar, 2.2f);
      const float x = logo.three.x - logo.letters.x, y = logo.three.y - logo.letters.y, z = logo.three.z - logo.letters.z;
      if (x * x + y * y + z * z > 0.10f)
        break;
      if (logo.shape == Three::Shadow)
        logo.shape = Three::Plain;              // the shadow has the colour of the text
    }
    return logo;
  }

  void DrawPanel(ImDrawList *draw, const ImVec2 &p, const ImVec2 &q)
  {
    const Look &look = kLooks[s_look];
    const float corner = look.corner * s_scale, shadow = look.shadow * s_scale;
    if (shadow > 0.0f)
      draw->AddRectFilled(ImVec2(p.x + shadow, p.y + shadow), ImVec2(q.x + shadow, q.y + shadow), Get32(Colour::Line), corner);
    draw->AddRectFilled(p, q, Get32(Colour::Panel), corner);
    draw->AddRect(p, q, Get32(Colour::Line), corner, 0, std::max(look.outline * s_scale, 1.0f));
  }

  void DrawBar(ImDrawList *draw, const ImVec2 &p, const ImVec2 &q, bool lineBelow)
  {
    const float line = std::max(kLooks[s_look].outline * s_scale, 1.0f);
    draw->AddRectFilled(p, q, Get32(Colour::Bar));
    draw->AddRectFilled(ImVec2(p.x, lineBelow ? q.y - line : p.y), ImVec2(q.x, lineBelow ? q.y : p.y + line), Get32(Colour::Line));
  }

  float Rounding()
  {
    return std::min(kLooks[s_look].corner, 10.0f) * s_scale;
  }

  void DrawSelected(ImDrawList *draw, const ImVec2 &p, const ImVec2 &q)
  {
    const Look &look = kLooks[s_look];
    const float corner = Rounding(), shadow = look.shadow * 0.6f * s_scale;
    const float outline = std::max(look.outline * 0.7f * s_scale, 1.0f);
    if (look.selected == Selected::Glass)
    {
      draw->AddRectFilled(p, q, IM_COL32(255, 255, 255, 46), corner);
      draw->AddRect(p, q, Get32(Colour::Accent, 0.8f), corner, 0, outline);
      return;
    }
    if (look.selected == Selected::Block)
      draw->AddRectFilled(ImVec2(p.x + shadow, p.y + shadow), ImVec2(q.x + shadow, q.y + shadow), Get32(Colour::Line), corner);
    draw->AddRectFilled(p, q, Get32(Colour::Accent), corner);
    if (look.selected == Selected::Block)
      draw->AddRect(p, q, Get32(Colour::Line), corner, 0, outline);
  }

  float KeyWidth(const char *key)
  {
    const float height = ImGui::GetFontSize() * 1.15f;
    return std::max(height, ImGui::CalcTextSize(key).x * 0.85f + height * 0.6f);
  }

  float DrawKey(ImDrawList *draw, float x, float middle, const char *key)
  {
    const float height = ImGui::GetFontSize() * 1.15f, width = KeyWidth(key), size = ImGui::GetFontSize() * 0.85f;
    const ImVec2 p(std::floor(x), std::floor(middle - height * 0.5f)), q(p.x + width, p.y + height);
    const float corner = std::min(kLooks[s_look].corner * 2.0f * s_scale, height * 0.5f);
    const ImVec2 text = ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, 0.0f, key);
    draw->AddRectFilled(p, q, Get32(Colour::Text, 0.08f), corner);
    draw->AddRect(p, q, Get32(Colour::Dim, 0.9f), corner, 0, 1.3f);
    draw->AddText(ImGui::GetFont(), size, ImVec2(p.x + (width - text.x) * 0.5f, middle - text.y * 0.5f), Get32(Colour::Text), key);
    return width;
  }

  namespace
  {
    // A small picture of a look: its backdrop, a panel, a selected line
    void DrawSample(ImDrawList *draw, const Look &look, const ImVec2 &p, const ImVec2 &q)
    {
      float from[3], to[3], accent[3];
      Targets(look, from, to, accent);
      const float corner = std::min(look.corner, 8.0f) * s_scale;
      draw->PushClipRect(p, q, true);
      draw->AddRectFilledMultiColor(p, q, U(V(from)), U(V(from)), U(V(to)), U(V(to)));
      if (look.effect == Effect::Lines)
      {
        for (float y = p.y; y < q.y; y += 4.0f)
          draw->AddRectFilled(ImVec2(p.x, y), ImVec2(q.x, y + 2.0f), IM_COL32(0, 0, 0, 90));
      }
      else if (look.effect == Effect::Dots)
      {
        for (float y = p.y + 5.0f; y < q.y; y += 11.0f)
          for (float x = p.x + 5.0f; x < q.x; x += 11.0f)
            draw->AddRectFilled(ImVec2(x, y), ImVec2(x + 2.0f, y + 2.0f), IM_COL32(0, 0, 0, 40));
      }
      else if (look.effect == Effect::Grid)
      {
        for (int i = 0; i < 4; i++)
          draw->AddLine(ImVec2(p.x, q.y - 3.0f - i * (9.0f - i)), ImVec2(q.x, q.y - 3.0f - i * (9.0f - i)), IM_COL32(230, 60, 190, 150 - i * 30));
      }
      const float w = q.x - p.x, h = q.y - p.y;
      const ImVec2 a(p.x + w * 0.12f, p.y + h * 0.18f), b(p.x + w * 0.88f, p.y + h * 0.82f);
      if (look.shadow > 0.0f)
        draw->AddRectFilled(ImVec2(a.x + 3.0f, a.y + 3.0f), ImVec2(b.x + 3.0f, b.y + 3.0f), U(V4(look.line)));
      draw->AddRectFilled(a, b, U(V4(look.panel)), corner);
      draw->AddRect(a, b, U(V4(look.line)), corner, 0, std::min(look.outline, 2.0f));
      const float lineHeight = (b.y - a.y) / 4.0f, left = a.x + w * 0.07f;
      const ImVec2 s0(a.x + w * 0.04f, a.y + lineHeight * 0.55f), s1(b.x - w * 0.04f, a.y + lineHeight * 1.75f);
      if (look.selected == Selected::Glass)
      {
        draw->AddRectFilled(s0, s1, IM_COL32(255, 255, 255, 60), corner * 0.6f);
        draw->AddRect(s0, s1, U(V(accent)), corner * 0.6f);
      }
      else
        draw->AddRectFilled(s0, s1, U(V(accent)), corner * 0.6f);
      draw->AddRectFilled(ImVec2(left, a.y + lineHeight * 2.35f), ImVec2(left + w * 0.42f, a.y + lineHeight * 2.35f + 3.0f), U(V(look.text)));
      draw->AddRectFilled(ImVec2(left, a.y + lineHeight * 3.1f), ImVec2(left + w * 0.30f, a.y + lineHeight * 3.1f + 3.0f), U(V(look.dim)));
      draw->PopClipRect();
    }

    // Something to choose that is drawn here. Returns whether it was pressed.
    bool Choice(int id, const ImVec2 &size, bool &under)
    {
      ImGui::PushID(id);
      ImGui::PushStyleColor(ImGuiCol_NavCursor, ImVec4(0, 0, 0, 0));
      const bool pressed = ImGui::InvisibleButton("choice", size, ImGuiButtonFlags_EnableNav);
      ImGui::PopStyleColor();
      under = (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible) || ImGui::IsItemHovered();
      ImGui::PopID();
      return pressed;
    }
  }

  void DrawTab(Util::Config::Node &config)
  {
    ImDrawList *draw = ImGui::GetWindowDrawList();
    const ImGuiStyle &style = ImGui::GetStyle();
    const float width = ImGui::GetContentRegionAvail().x;
    const float gap = style.ItemSpacing.x;
    const float line = ImGui::GetTextLineHeight();
    const Look &look = kLooks[s_look];

    Rows::Heading("Look");
    constexpr int kColumns = 5;
    const ImVec2 card(std::floor((width - gap * (kColumns - 1)) / kColumns), 100.0f + line + style.ItemSpacing.y);
    const char *about = look.about;
    ImGui::PushID("looks");
    for (int i = 0; i < kLookCount; i++)
    {
      if (i % kColumns)
        ImGui::SameLine(0.0f, gap);
      const ImVec2 p = ImGui::GetCursorScreenPos();
      bool under;
      if (Choice(i, card, under))
        Store(config, "MenuLook", i);
      if (under)
        about = kLooks[i].about;
      const ImVec2 q(p.x + card.x, p.y + 96.0f);
      DrawSample(draw, kLooks[i], ImVec2(p.x + 4.0f, p.y + 4.0f), ImVec2(q.x - 4.0f, q.y - 4.0f));
      if (i == s_look)
        draw->AddRect(ImVec2(p.x + 1.5f, p.y + 1.5f), ImVec2(q.x - 1.5f, q.y - 1.5f), Get32(Colour::Accent), 4.0f, 0, 3.0f);
      if (under)
        draw->AddRect(ImVec2(p.x - 2.0f, p.y - 2.0f), ImVec2(q.x + 2.0f, q.y + 2.0f), Get32(Colour::Text), 6.0f, 0, 2.0f);
      const ImVec2 text = ImGui::CalcTextSize(kLooks[i].name);
      draw->AddText(ImVec2(p.x + (card.x - text.x) * 0.5f, q.y + 4.0f), Get32(under || i == s_look ? Colour::Text : Colour::Dim), kLooks[i].name);
    }
    ImGui::PopID();

    Rows::Heading("Accent color");
    const float step = std::floor(width / float(kAccentCount + 1));
    const char *name = s_accent > 0 ? kAccents[s_accent - 1].name : "Match the look";
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, style.ItemSpacing.y));
    ImGui::PushID("accents");
    for (int i = 0; i <= kAccentCount; i++)
    {
      if (i)
        ImGui::SameLine(0.0f, 0.0f);
      const ImVec2 p = ImGui::GetCursorScreenPos();
      bool under;
      if (Choice(i, ImVec2(step, 44.0f), under))
        Store(config, "MenuAccent", i);
      if (under)
        name = i ? kAccents[i - 1].name : "Match the look";
      const ImVec2 middle(p.x + step * 0.5f, p.y + 22.0f);
      const float *colour = i ? kAccents[i - 1].colour : look.accent;
      const float radius = std::min(step * 0.5f - 6.0f, 15.0f);
      draw->AddCircleFilled(middle, radius, U(V(colour)));
      draw->AddCircle(middle, radius, Get32(Colour::Dim, 0.5f), 0, 1.0f);
      if (i == 0)                 // the look's own
        draw->AddCircleFilled(middle, radius * 0.35f, Get32(Light(colour) > 0.56f ? Colour::Bar : Colour::Text));
      if (i == s_accent)
        draw->AddCircle(middle, radius + 4.0f, Get32(Colour::Accent), 0, 2.5f);
      if (under)
        draw->AddCircle(middle, radius + 4.0f, Get32(Colour::Text), 0, 2.5f);
    }
    ImGui::PopID();
    ImGui::PopStyleVar();
    ImGui::Indent(Rows::Indent());
    ImGui::TextUnformatted(name);
    ImGui::TextDisabled("%s", about);
    ImGui::Unindent(Rows::Indent());
  }
}

#endif // __SWITCH2__
