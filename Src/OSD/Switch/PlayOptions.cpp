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
 * PlayOptions.cpp
 *
 * Model3NX2 (December 2026). See PlayOptions.h.
 */

#ifdef __SWITCH2__

#include "PlayOptions.h"
#include "GamePresets.h"
#include "SideArt.h"
#include "Rows.h"
#include "Pkgs/imgui/imgui.h"
#include <algorithm>
#include <cmath>
#include <string>

namespace PlayOptions
{
  void AddSettings(Util::Config::Node *config)
  {
    config->Set("HandheldScreen120Hz", true, "Play");
    config->Set("LowestResolution", 50, "Play", 50, 100);
    config->Set("DockedBoost", 0, "Play", 0, 2);
    config->Set("AdvancedSettings", false, "Play");
    config->Set<std::string>("LastGame", "", "Play", "", "");       // where the cursor of the game list starts
    config->Set("ShowRefreshRate", false, "Advanced");
    // Were in Supermodel.ini only. The defaults are those of the code that reads them.
    config->Set("New3DAsyncLOS", true, "Advanced");
    config->Set("New3DEarlyDepth", false, "Advanced");
    config->Set("New3DBatchedDraws", 0, "Advanced", 0, 4);
    config->Set("JitNativeFP", true, "Advanced");
    config->Set("JitInlineDEC", true, "Advanced");
    config->Set("JitChainIndirect", true, "Advanced");
    config->Set("LogCpuWait", false, "Advanced");
  }

  namespace
  {
    bool s_reset = false;             // this frame, every advanced setting gets its default
    const char *s_help = nullptr;     // of the setting under the cursor

    void Help(const char *text)
    {
      if (Rows::Under())
        s_help = text;
    }

    // In the advanced list the help is shown below it, for the line under the cursor
    void Check(Util::Config::Node &config, const char *key, const char *label, bool normal, const char *help)
    {
      bool value = config[key].ValueAsDefault<bool>(normal);
      const bool changed = Rows::Switch((std::string(label) + "##" + key).c_str(), &value);
      Help(help);
      if (s_reset)
        value = normal;
      if (changed || s_reset)
        config.Set(key, value);
    }

    struct Choice { int value; const char *text; };

    // Returns the value chosen by the player, or -1
    template <int N>
    int Combo(const char *key, const char *label, int value, const Choice (&choices)[N], const char *help, const char *about = nullptr)
    {
      const char *names[N + 1];
      int current = N;              // a value of the player's own, from Supermodel.ini
      const std::string own = std::to_string(value);
      names[N] = own.c_str();
      for (int i = 0; i < N; i++)
      {
        names[i] = choices[i].text;
        if (choices[i].value == value)
          current = i;
      }
      const bool changed = Rows::Choice((std::string(label) + "##" + key).c_str(), &current, names, current == N ? N + 1 : N, about);
      Help(help);
      return changed ? choices[current].value : -1;
    }

    template <int N>
    void Choose(Util::Config::Node &config, const char *key, const char *label, int normal, const Choice (&choices)[N], const char *help, const char *about = nullptr)
    {
      const int chosen = Combo(key, label, config[key].ValueAsDefault<int>(normal), choices, help, about);
      if (s_reset)
        config.Set(key, normal);
      else if (chosen >= 0)
        config.Set(key, chosen);
    }

    // What the screen and the speed settings come to, in both places
    void ShowSpeed(const Util::Config::Node &config)
    {
      const bool fast = config["HandheldScreen120Hz"].ValueAsDefault<bool>(true);
      const int vsync = ReadVSync(config);
      std::string lines;
      const char *speed = config["RefreshRate"].ValueAsDefault<float>(60.0f) < 59.0f ? "57.5" : "60";
      for (const bool docked : { false, true })
      {
        const bool wait = WaitsForScreen(vsync, docked);
        const bool limit = config["Throttle"].ValueAsDefault<bool>(true) || (!wait && vsync != VSyncOff);
        std::string text = docked ? "TV: 60 Hz" : fast && (limit || !wait) ? "Handheld: 120 Hz with VRR" : "Handheld: 60 Hz";
        if (limit)
          text += std::string(", games at ") + speed + " FPS";
        else
          text += wait ? ", the screen sets the speed (60 FPS)" : ", NO LIMIT: games run too fast";
        if (wait && limit)
          text += ", waiting for the screen";
        if (docked && limit && speed[0] == '5')
          text += " (a frame is shown twice now and then)";
        lines += (docked ? "\n" : "") + text;
      }
      Rows::Note(lines.c_str());
    }

    void DrawList(Util::Config::Node &config)
    {
      const bool newEngine = config["New3DEngine"].ValueAsDefault<bool>(true);
      const bool jit = config["PowerPCJit"].ValueAsDefault<bool>(true);

      Rows::Heading("Screen and speed");
      {
        static const Choice vsync[] = { { VSyncOff, "Off" }, { VSyncDocked, "Only in the dock" }, { VSyncOn, "Always" } };
        const int chosen = Combo("VSync", "VSync", ReadVSync(config), vsync,
          "Waits for the screen before each frame. A 60 Hz TV can look more even with it. The 120 Hz VRR screen follows the game and does not need it.");
        if (chosen >= 0 || s_reset)
          config.Set("VSync", s_reset ? int(VSyncOff) : chosen);
      }
      Check(config, "Throttle", "Speed limiter", true,
        "Keeps games at their speed. Without it VSync has to do that, or they run too fast. With VSync only in the dock, handheld play is always limited.");
      {
        static const Choice speeds[] = { { 60, "60 FPS (fits a TV)" }, { 57, "57.5 FPS (as the arcade machines)" } };
        const int chosen = Combo("RefreshRate", "Game speed", config["RefreshRate"].ValueAsDefault<float>(60.0f) < 59.0f ? 57 : 60, speeds,
          "The machines ran at 57.5 FPS. The 120 Hz VRR screen can show that evenly. A 60 Hz TV has to repeat a frame now and then.");
        if (chosen >= 0 || s_reset)
          config.Set("RefreshRate", chosen == 57 && !s_reset ? 57.524f : 60.0f);
      }
      ShowSpeed(config);
      Check(config, "ShowRefreshRate", "Show the screen's refresh rate during a game", false,
        "In the top left corner, next to the frame rate if that is shown: 120Hz VRR or 60Hz, as the screen reports it.");

      Rows::Heading("Picture");
      const int supersampling = config["Supersampling"].ValueAsDefault<int>(1);
      const bool presets = GamePresets::Graphics(config);
      ImGui::BeginDisabled(supersampling > 1 || presets);
      {
        int scale = std::clamp(config["RenderScale"].ValueAsDefault<int>(100), 25, 100);
        const bool changed = Rows::Slider("Render scale##RenderScale", &scale, 25, 100, "%d%%");
        Help("Draws everything smaller all the time and enlarges it: less work for the graphics chip. Not used together with supersampling.");
        if (changed || s_reset)
          config.Set("RenderScale", s_reset ? 100 : scale);
      }
      static const Choice filters[] = { { 1, "Sharp" }, { 0, "Soft" } };
      Choose(config, "RenderScaleFilter", "Enlarging, for a render scale below 100%", 1, filters, "How the smaller picture is enlarged.");
      ImGui::EndDisabled();
      static const Choice samples[] = { { 1, "Off" }, { 2, "2x2" }, { 3, "3x3" }, { 4, "4x4 (very heavy)" } };
      ImGui::BeginDisabled(presets);
      Choose(config, "Supersampling", "Supersampling", 1, samples, presets ? "Now chosen for each game: see Best picture for each game." :
        "Draws everything larger and shrinks it: smooth edges, 4 to 16 times the work. In the dock, faster clocks help. Try 2x2 first.");
      ImGui::EndDisabled();
      static const Choice smooth[] = { { 0, "None (pixels)" }, { 2, "Bilinear" }, { 3, "Bicubic" }, { 1, "Biquintic" } };
      Choose(config, "UpscaleMode", "Smoothing of the 2D layers", 2, smooth, "For text, scores and backgrounds.");
      static const Choice colours[] = { { 0, "Off" }, { 1, "Japanese arcade screen" }, { 2, "Studio monitor (PVM)" }, { 3, "TV, Japan" }, { 4, "TV, USA" }, { 5, "TV, Europe" } };
      Choose(config, "CRTcolors", "Colors of an old screen", 0, colours, "Changes the colors to those of a tube screen of the time.");
      Check(config, "WideScreen", "Widescreen", false, "Shows more of the 3D scene at the sides. Some games leave gaps there. More work for the graphics chip.");
      Check(config, "WideBackground", "Stretch the background in widescreen", false, "Stretches the 2D background to the full width.");
      Check(config, "Stretch", "Stretch the picture to 16:9", false, "Fills the screen without black bars. Everything gets wider.");
      Check(config, "NoWhiteFlash", "No white flashes", false, "Keeps the last picture where a game turns the screen white between scenes. In Virtua Cop 2: no flash when you shoot.");

      Rows::Heading("Crosshairs");
      static const Choice who[] = { { 0, "None" }, { 1, "Player 1" }, { 2, "Player 2" }, { 3, "Both" } };
      Choose(config, "Crosshairs", "Show for", 0, who, "Supermodel's own crosshairs. The Lost World has an aim circle without them.");
      {
        static const Choice styles[] = { { 0, "Lines" }, { 1, "Picture (Assets folder)" } };
        const int chosen = Combo("CrosshairStyle", "Style", config["CrosshairStyle"].ValueAsDefault<std::string>("vector") == "bmp", styles,
          "The pictures are p1crosshair.bmp and p2crosshair.bmp in the Assets folder on the SD card.");
        if (chosen >= 0 || s_reset)
          config.Set("CrosshairStyle", std::string(chosen == 1 && !s_reset ? "bmp" : "vector"));
      }

      Rows::Heading("Model 2 games");
      static const Choice seeThrough[] = { { 0, "Fine dots" }, { 1, "Dots, as on the arcade screen" }, { 2, "Smooth" } };
      Choose(config, "Transparency", "See-through surfaces", 0, seeThrough, "Model 2 draws every other pixel of glass and shadows. Smooth mixes the colors instead.");
      Check(config, "Model2Quads", "Four-sided polygons", true, "As the hardware draws them. Off: two triangles each, a little less work, but textures can bend.");
      Check(config, "HighLevelGeometrizer", "Fast geometry", true, "Off: runs the program of the geometry chips. Much slower, only a test if 3D objects are wrong.");

      Rows::Heading("3D engine of the Model 3 games");
      {
        static const Choice engines[] = { { 1, "New" }, { 0, "Old (not tested on Switch 2)" } };
        const int chosen = Combo("New3DEngine", "Engine", newEngine, engines,
          "The old engine is less exact. The resolution that drops in heavy scenes needs the new one.");
        if (chosen >= 0 || s_reset)
          config.Set("New3DEngine", s_reset || chosen == 1);
      }
      ImGui::BeginDisabled(!newEngine);
      Check(config, "QuadRendering", "Real four-sided polygons", false, "Closer to the original hardware, but heavy. Not tested on Switch 2.");
      Check(config, "New3DAsyncLOS", "Do not wait for depth reads", true, "Games ask whether something is in sight. On: the answer comes a frame later and nothing waits.");
      Check(config, "New3DEarlyDepth", "Skip hidden pixels early", false, "Can save graphics time in crowded scenes. It made no difference on the first Switch.");
      static const Choice batches[] = { { 0, "Off" }, { 1, "Automatic" }, { 3, "Base instance" }, { 4, "Attribute" } };
      Choose(config, "New3DBatchedDraws", "Draw objects in groups", 0, batches, "Less work for the processor, more for the graphics chip. Off was fastest on the first Switch.");
      ImGui::EndDisabled();
      ImGui::BeginDisabled(newEngine);
      Check(config, "MultiTexture", "Old engine: several texture sheets", false, "Only for the old engine.");
      ImGui::EndDisabled();

      Rows::Heading("Emulation");
      {
        static const Choice boards[] = { { 0, "As each game's board" }, { 66, "66 MHz (Step 1.0)" }, { 100, "100 MHz (Step 1.5)" }, { 166, "166 MHz (Step 2.x)" } };
        const int chosen = Combo("PowerPCFrequency", "Speed of the emulated processor (Model 3)", int(config["PowerPCFrequency"].ValueAsDefault<unsigned>(0)), boards,
          "Step 1.0: Virtua Fighter 3, Scud Race. Step 1.5: Le Mans 24. Step 2: Daytona 2, Sega Rally 2. Another speed can make a game slow down or behave strangely.");
        if (chosen >= 0 || s_reset)
          config.Set("PowerPCFrequency", unsigned(s_reset ? 0 : chosen));
      }
      Check(config, "MultiThreaded", "Use several processor cores", true, "Main board, sound and drive board each get a core. Off is much slower.");
      ImGui::BeginDisabled(!config["MultiThreaded"].ValueAsDefault<bool>(true));
      Check(config, "GPUMultiThreaded", "Draw while the game computes", true, "Off: one after the other. Slower, but a test if a game shows wrong graphics.");
      ImGui::EndDisabled();
      Check(config, "PowerPCJit", "Recompiler", true, "Turns the game's code into code for this processor. Off is far too slow to play, and only a test if a game crashes.");
      ImGui::BeginDisabled(!jit);
      Check(config, "JitNativeFP", "Recompiler: native floating point", true, "Turn off if a game behaves strangely. Slower.");
      Check(config, "JitInlineDEC", "Recompiler: fast timer reads", true, "Turn off as a test if a game's timing is wrong.");
      Check(config, "JitChainIndirect", "Recompiler: direct jumps", true, "Turn off as a test if a game crashes.");
      ImGui::EndDisabled();
      Check(config, "IdleSkip", "Skip idle loops", true, "Does not compute while a game only waits. Saves processor time.");

      Rows::Heading("Log");
      Check(config, "ShowFrameRate", "Write speed and timings to Supermodel.log", true, "Every 5 seconds. Leave it on while testing: the logs need it.");
      Check(config, "LogCpuWait", "Write what the game waits for", false, "For finding faults. Holds a game up for a moment.");

      s_reset = Rows::Press("Reset the advanced settings");       // carried out in the next frame
      Help("Sets everything in this list back to how it came.");
    }
  }

  int ReadVSync(const Util::Config::Node &config)
  {
    const std::string value = config["VSync"].ValueAsDefault<std::string>("0");
    return value == "2" ? VSyncDocked : value == "1" || value == "true" ? VSyncOn : VSyncOff;
  }

  bool WaitsForScreen(int vsync, bool docked)
  {
    return vsync == VSyncOn || (vsync == VSyncDocked && docked);
  }

  void Draw(Util::Config::Node &config)
  {
    s_help = nullptr;
    const bool reset = s_reset;     // these are not part of the list
    s_reset = false;

    Rows::Heading("Picture");
    bool presets = GamePresets::Graphics(config);
    if (Rows::Switch("Best picture for each game", &presets, "Resolution, supersampling, render scale and how far the 3D may drop, chosen for each game."))
      config.Set("GraphicsPresets", presets);

    const bool room = SideArt::HasRoom(config);
    ImGui::BeginDisabled(!room);
    static const Choice art[] = { { SideArt::Off, "Off (black)" }, { SideArt::Automatic, "Automatic" }, { SideArt::WholeCover, "Whole cover" },
                                  { SideArt::FilledCover, "Cover, filled" }, { SideArt::Design, "Arcade design" } };
    Choose(config, SideArt::kSetting, "Artwork beside the game", SideArt::Automatic, art, nullptr,
           room ? "Automatic: your own picture in the Bezels folder, or the game's cover, or an arcade design."
                : "Widescreen or stretch is on: there are no black bars to fill.");
    ImGui::EndDisabled();

    ImGui::BeginDisabled(GamePresets::Graphics(config));
    static const Choice lowest[] = { { 100, "Never" }, { 75, "Down to 75%" }, { 50, "Down to 50%" } };
    Choose(config, "LowestResolution", "Lower the 3D resolution in heavy scenes", 50, lowest, nullptr,
           GamePresets::Graphics(config) ? "Now chosen for each game." : "Only while the graphics chip falls behind. For a moment it goes lower still if a frame would be late.");
    ImGui::EndDisabled();
    s_reset = reset;
  }

  void DrawSpeed(Util::Config::Node &config)
  {
    const bool reset = s_reset;
    s_reset = false;
    Rows::Heading("Even play");
    bool fast = config["HandheldScreen120Hz"].ValueAsDefault<bool>(true);
    if (Rows::Switch("120 Hz screen with VRR (handheld)", &fast, "Games do not get more FPS: a frame is shown the moment it is ready."))
      config.Set("HandheldScreen120Hz", fast);
    static const Choice boost[] = { { 0, "Off" }, { 1, "Medium" }, { 2, "High" } };
    Choose(config, "DockedBoost", "Faster clocks in the dock", 0, boost, nullptr, "Within the system's own limits. Warmer and louder. Off above 80 degrees.");
    s_reset = reset;
  }

  void DrawAdvanced(Util::Config::Node &config)
  {
    bool show = config["AdvancedSettings"].ValueAsDefault<bool>(false);
    Rows::Heading("More");
    if (Rows::Switch("Advanced settings", &show, show ? nullptr : "Everything else the emulator can be told, for each part of it."))
      config.Set("AdvancedSettings", show);
    if (!show)
    {
      s_reset = false;
      return;
    }

    DrawList(config);
  }

  float HelpHeight(const Util::Config::Node &config)
  {
    // Two lines, always, so that the list stays where it is
    return config["AdvancedSettings"].ValueAsDefault<bool>(false) ? std::floor(ImGui::GetFontSize() * 2.3f) : 0.0f;
  }

  void DrawHelp(const Util::Config::Node &config)
  {
    if (!config["AdvancedSettings"].ValueAsDefault<bool>(false))
      return;
    const ImVec2 at = ImGui::GetCursorScreenPos();
    ImGui::GetWindowDrawList()->AddLine(at, ImVec2(at.x + ImGui::GetContentRegionAvail().x, at.y), ImGui::GetColorU32(ImGuiCol_Separator));
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + std::floor(ImGui::GetFontSize() * 0.4f));
    Rows::Note(s_help ? s_help : " ");
  }
}

#endif // __SWITCH2__
