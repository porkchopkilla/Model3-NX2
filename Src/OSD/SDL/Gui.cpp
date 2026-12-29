#include "SDLIncludes.h"
#include <GL/glew.h>
#include <cstring>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>
#include <filesystem>
#include <memory>
#include <thread>
#include <map>
#include <set>
#include <system_error>
#include "GameLoader.h"
#include "../../Pkgs/imgui/imgui.h"
#include "../../Pkgs/imgui/imgui_internal.h"
#include "../../Pkgs/imgui/imgui_impl_sdl2.h"
#include "../../Pkgs/imgui/imgui_impl_opengl3.h"
#include "../../Util/NewConfig.h"
#include "../../Util/ConfigBuilders.h"
#include "../Src/OSD/SDL/SDLInputSystem.h"
#include "../Src/Inputs/Inputs.h"
#include "Main.h"
#ifdef __SWITCH__
#include "../Switch/SwitchPlatform.h"
#ifdef __SWITCH2__
#include "../Switch/AimConfig.h"
#include "../Switch/ButtonsTab.h"
#include "../Switch/ControllerTab.h"
#include "../Switch/GameSettings.h"
#include "../Switch/GameButtons.h"
#include "../Switch/Updater.h"
#include "../Switch/CoverNames.h"
#include "../Switch/UpdateScreen.h"
#include "../Switch/PlayOptions.h"
#include "../Switch/Themes.h"
#include "../Switch/Rows.h"
#include "../Switch/Covers.h"
#include "../Switch/MenuPads.h"
#include "../Switch/ControlsScreen.h"
#include "../Switch/GamePresets.h"
#include "../Switch/GameShare.h"
#include "../Switch/Notice.h"
#include "../Switch/RunState.h"
#include "../Switch/StartAnew.h"
#include "../Switch/RomScreen.h"
#endif
#include <deque>

#ifndef __SWITCH2__         // Covers.cpp there
// Game covers: PNG and JPEG decoding (stb_image, public domain / MIT)
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO_WARNINGS
#include "../../Pkgs/stb_image.h"
#endif

static SDL_Window *s_guiWindow = nullptr;    // see TakeGuiWindow() in Gui.h
static SDL_GLContext s_guiContext = nullptr;
#endif

#ifdef _WIN32
    #include "../Src/OSD/Windows/DirectInputSystem.h"
#endif // _WIN32

/*
Quick description on the GUI stuff
----------------------------------

- Using imgui because I didn't want to suck in 1000 other dependancies.
- GUI will only show up if supermodel is run without command line paramaters, so existing loaders etc should be completely
  uneffected by this code.
- All controls are completely dynamic, they are created from the settings themselves. So if new settings are added/removed
  they will automatically show up in the GUI, no modifications are required to this code.
- To make this work I added some constraints to the options. For example now you can add a min/max for settings, or add a
  list of possible values. Previously without constraints the code might just silently fail or fall over if you passed
  invalid values.
- The constraints are variants. A c++ variant is exactly the same as a C union, just type safe. So for our options we can
  store bool, unsigned, int, float and std::string. More types could be added but this is enough for now.

  TODO
  ----

 - Some options are just enums which are raw numbers and not user friendly. Probably best replaced with strings.
 - Resolution stuff could be handled better, ie push a list of possible resolutions. Might need to combine into
   a single string or something.
 - Per game options. Need some code to get a diff of possible configs I think.
*/


static void WriteGameNode(Util::Config::Node& baseNode, const Util::Config::Node& diffNode, Util::Config::Node& writeNode, const std::string& group)
{
    for (const auto& n : baseNode) {

        if (n.IsLeaf() && n.Exists()) {

            auto& key = n.Key();
            auto  val = n.GetValue();

            if (val) {

                auto vRange = val->GetValueRange();

                if (vRange->GetGroup() != group) {
                    continue;
                }

                auto s1 = baseNode[key].ValueAs<std::string>();
                auto s2 = diffNode[key].ValueAs<std::string>();

                if (s1 != s2) {
                    writeNode[key] = s2;
                }
            }
        }
    }
}

static std::string NodeToString(Util::Config::Node& config)
{
    std::string s;

    for (const auto& n : config) {

        if (n.IsLeaf() && n.Exists()) {

            auto& key = n.Key();

            auto val = config[key].ValueAs<std::string>();

            s += key;
            s += " ";
            s += val;
            s += "\n";
        }
    }

    return s;
}

static void UpdateTempValues(Util::Config::Node& config, const std::string group, bool init)
{
    for (auto it = config.begin(); it != config.end(); ++it)
    {
        if (it->IsLeaf() && it->Exists()) {

            auto key = it->Key();
            auto val = it->GetValue();

            if (val) {

                auto vRange = val->GetValueRange();

                if (vRange) {

                    if (vRange->GetGroup() == group) {

                        auto index = vRange->GetIndex();

                        switch (index) {
                        case 0:             // bool
                        {
                            if (init) { vRange->tempValue = config[key].ValueAs<bool>(); }
                            else { config.Set(key, std::get<bool>(vRange->tempValue)); }
                            break;
                        }
                        case 1:             // unsigned
                        {
                            if (init) { vRange->tempValue = config[key].ValueAs<unsigned>(); }
                            else { config.Set(key, std::get<unsigned>(vRange->tempValue)); }
                            break;
                        }
                        case 2:             // int
                        {
                            if (init) { vRange->tempValue = config[key].ValueAs<int>(); }
                            else { config.Set(key, std::get<int>(vRange->tempValue)); }
                            break;
                        }
                        case 3:             // float
                        {
                            if (init) { vRange->tempValue = config[key].ValueAs<float>(); }
                            else { config.Set(key, std::get<float>(vRange->tempValue)); }
                            break;
                        }
                        case 4:             // std::string
                        {
                            if (init) { vRange->tempValue = config[key].ValueAs<std::string>(); }
                            else { config.Set(key, std::get<std::string>(vRange->tempValue)); }
                            break;
                        }
                        }

                        it->GetValue()->SetValueRange(vRange);      // setting a new key could erase value range so make sure to re-add it
                    }
                }
            }  
        }
    }
}

// Name shown in the settings for a config key. The key itself (the name in
// Supermodel.ini) never changes.
static std::string DisplayName(const std::string& key)
{
#ifdef __SWITCH__
    if (key == "ShowFrameRate")   return "Write FPS to Supermodel.log";
    if (key == "ShowFPSOnScreen") return "Show FPS on screen";
#endif
    return key;
}

static void CreateControls(Util::Config::Node& config, const std::string group)
{
    for (auto it = config.begin(); it != config.end(); ++it)
    {
        if (it->IsLeaf() && it->Exists()) {

            auto key = it->Key();
            auto val = it->GetValue();

#ifdef __SWITCH__
            // The resolution is chosen with the "Resolution" selector above the tabs.
            if (key == "XResolution" || key == "YResolution")
                continue;
            // Core tab: only the emulated CPU speed, drawn by DrawPowerPCFrequency();
            // the rest stays as the .ini sets it.
            if (group == "Core")
                continue;
#endif

            // Text shown next to the control ("##key" keeps the ImGui ID unique)
            const std::string label = DisplayName(key) + "##" + key;

            if (val) {

                auto vRange = val->GetValueRange();

                if (vRange) {

                    if (vRange->GetGroup() == group) {

                        auto index = vRange->GetIndex();
                        auto& list = vRange->GetList();

                        // create a lambda to process combo box

                        auto ProcessCombo = [&](auto* valuePtr) 
                        {
                            using T = std::decay_t<decltype(*valuePtr)>;

                            int selectedIndex = 0;
                            int loopCount = 0;
                            std::vector<std::string> sVector;
                            std::vector<const char*> sVectorChar;

                            for (auto& l : list) {
                                auto value = std::get<T>(l);
                                sVector.emplace_back(std::to_string(value));

                                if (value == *valuePtr) {
                                    selectedIndex = loopCount;
                                }
                                loopCount++;
                            }

                            for (auto& s : sVector) {
                                sVectorChar.emplace_back(s.c_str());   // store pointer to the data
                            }

                            ImGui::Combo(label.c_str(), &selectedIndex, sVectorChar.data(), (int)sVectorChar.size());
                            vRange->tempValue = list[selectedIndex];
                        };

                        auto ProcessScalar = [&](auto valuePtr, ImGuiDataType type)
                        {
                            using T = std::decay_t<decltype(*valuePtr)>;
                            auto min_ = std::get<T>(vRange->GetMin());
                            auto max_ = std::get<T>(vRange->GetMax());
                            ImGui::SliderScalar(label.c_str(), type, valuePtr, &min_, &max_);
                        };
                        
                        auto ProcessControls = [&](auto valuePtr, ImGuiDataType type)
                        {
                            if (vRange->HasMinMax()) {
                                ProcessScalar(valuePtr, type);
                            }
                            else if (list.size()) {
                                ProcessCombo(valuePtr);
                            }
                            else {
                                ImGui::InputScalar(label.c_str(), type, valuePtr);
                            }
                        };


                        switch (index) {
                        case 0:             // bool
                        {
                            auto p = std::get_if<bool>(&vRange->tempValue);
                            ImGui::Checkbox(label.c_str(), p);
                            break;
                        }
                        case 1:             // unsigned
                        {
                            auto p = std::get_if<unsigned>(&vRange->tempValue);
                            ProcessControls(p, ImGuiDataType_U32);
                            break;
                        }
                        case 2:             // int
                        {
                            auto p = std::get_if<int>(&vRange->tempValue);
                            ProcessControls(p, ImGuiDataType_S32);
                            break;
                        }
                        case 3:             // float
                        {
                            auto p = std::get_if<float>(&vRange->tempValue);
                            ProcessControls(p, ImGuiDataType_Float);
                            break;
                        }
                        case 4:             // std::string
                        {
                            auto p = std::get_if<std::string>(&vRange->tempValue)->c_str();
                            auto& option = std::get<std::string>(vRange->tempValue);

                            auto& list = vRange->GetList();

                            if (list.size()) {

                                int selectedIndex = 0;
                                int loopCount = 0;
                                std::vector<const char*> sVector;

                                for (auto& l : list) {
                                    auto& item = std::get<std::string>(l);
                                    if (option == item) {
                                        selectedIndex = loopCount;
                                    }
                                    sVector.emplace_back(item.c_str());
                                    loopCount++;
                                }

                                ImGui::Combo(label.c_str(), &selectedIndex, sVector.data(), (int)sVector.size());
                                vRange->tempValue = list[selectedIndex];
                            }
                            else {
                                char buffer[256];
                                std::strcpy(buffer, p);
                                ImGui::InputText(key.c_str(), buffer, IM_ARRAYSIZE(buffer));
                                option = buffer;     // update temp buffer
                            }

                            break;
                        }
                        }
                    }
                }
            }
        }
    }
}

static void SetDefaultKeyVal(std::shared_ptr<CInput> input)
{
    std::string key = std::string("Input") + input->id;

    auto defaultConfig = DefaultConfig();

    auto mapping = defaultConfig[key.c_str()].ValueAs<std::string>();

    // update input with value from our default config
    input->SetMapping(mapping.c_str());
}

static std::vector<std::string> SplitByComma(const std::string& input) 
{
    std::vector<std::string> result;
    size_t start = 0;
    size_t end;

    while ((end = input.find(',', start)) != std::string::npos) {
        result.emplace_back(input.substr(start, end - start));
        start = end + 1;
    }

    // Add the last segment (or the whole string if no commas)
    result.emplace_back(input.substr(start));
    return result;
}

static std::string JoinByComma(const std::vector<std::string>& list)
{
    std::string result;
    for (size_t i = 0; i < list.size(); i++) {
        result += (i ? "," : "") + list[i];
    }
    return result;
}

struct KeyBindState
{
    std::shared_ptr<CInput> input;
    bool waitingForInput = false;
    int processKeyCount = 0;            // we need to let the gui draw a frame or two before blocking for key input

    void Reset()
    {
        input = nullptr;
        waitingForInput = false;
        processKeyCount = 0;
    }
};

static void BindKeys(Util::Config::Node& config, KeyBindState& kb, bool openPopup)
{
    bool finish = false;
    bool appendPressed = false;

    if (openPopup) {
        ImGui::OpenPopup("Key Binding");
    }

    if (ImGui::BeginPopupModal("Key Binding", NULL, ImGuiWindowFlags_AlwaysAutoResize)) {

        if (ImGui::BeginTable("ShortcutTable", 3, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg)) {

            ImGui::TableSetupColumn("Action");
            ImGui::TableSetupColumn("Keys");
            ImGui::TableSetupColumn("Invert", ImGuiTableColumnFlags_WidthFixed);
            ImGui::TableHeadersRow();

            auto keyList = SplitByComma(kb.input->GetMapping());
            bool analog = (kb.input->flags & (INPUT_FLAGS_ANALOG | INPUT_FLAGS_AXIS)) != 0;

            for (size_t i = 0; i < keyList.size(); i++) {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::Text("%s", kb.input->label);
                ImGui::TableNextColumn();
                ImGui::Text("%s", keyList[i].c_str());
                ImGui::TableNextColumn();

                // Invert: only for a whole mouse or joystick axis on an analog control (eg JOY1_XAXIS <-> JOY1_XAXIS_INV)
                bool inverted = false;
                std::string toggled;
                bool invertible = analog && CInputSystem::ToggleAxisInversion(keyList[i], inverted, toggled);
                ImGui::PushID((int)i);
                ImGui::BeginDisabled(!invertible || kb.waitingForInput);
                if (ImGui::Checkbox("##Invert", &inverted)) {
                    keyList[i] = toggled;
                    kb.input->SetMapping(JoinByComma(keyList).c_str());
                    kb.input->StoreToConfig(&config);
                }
                ImGui::EndDisabled();
                ImGui::PopID();
            }

            ImGui::EndTable();
        }

        ImGui::Spacing(); // Adds default vertical spacing

        if (kb.waitingForInput) {

            ImVec4 color = ImVec4(1.0f, 1.0f, 0.0f, 1.0f); // bright yellow
            color.w = 0.7f + 0.3f * 0.1f; // modulate alpha

            ImGui::PushStyleColor(ImGuiCol_Text, color);
            ImGui::Text("Waiting for key input. Press esc to cancel.");
            ImGui::PopStyleColor();

            kb.processKeyCount++;
        }
        else {
            ImGui::NewLine();
        }
        ImGui::Spacing(); // Adds default vertical spacing


        if (kb.waitingForInput) {
            ImGui::BeginDisabled();
        }

        if (ImGui::Button("Set", ImVec2(120, 0))) {
            kb.input->ClearMapping();
            appendPressed = true;
        }

        if (ImGui::Button("Append", ImVec2(120, 0))) {
            appendPressed = true;
        }

        if (ImGui::Button("Clear", ImVec2(120, 0))) {
            kb.input->ClearMapping();
            kb.input->StoreToConfig(&config);
        }

        if (ImGui::Button("Default", ImVec2(120, 0))) {
            SetDefaultKeyVal(kb.input);
            kb.input->StoreToConfig(&config);
        }

        if (ImGui::Button("Finish", ImVec2(120, 0))) {
            ImGui::CloseCurrentPopup();
            finish = true;
        }

        if (kb.waitingForInput) {
            ImGui::EndDisabled();
        }

        ImGui::EndPopup();

        if (kb.processKeyCount > 2) {           // kind of cludge logic. We need to draw at least once to update the GUI, configure is a blocking function so the GUI will basically freeze until we press a button. Time out might make sense

            auto system = kb.input->GetInputSystem();

            system->UngrabMouse();
            kb.input->Configure(true);
            system->GrabMouse();

            kb.input->StoreToConfig(&config);
            kb.processKeyCount = 0;
            kb.waitingForInput = false;
        }

        if (appendPressed) {
            kb.waitingForInput = true;
        }

        if (finish) {
            kb.Reset();
        }
    }
}

static void AddKeys(Util::Config::Node& config, KeyBindState& kb, std::vector<std::shared_ptr<CInput>> keyInputs)
{
    bool openPopup = false;

    for (auto& k : keyInputs) {
        auto mapping    = k->GetMapping();
        auto group      = k->GetInputGroup();
        auto label      = k->label;

        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::Text("%s", group);
        ImGui::TableSetColumnIndex(1);
        if (ImGui::Selectable(label, false, ImGuiSelectableFlags_AllowDoubleClick | ImGuiSelectableFlags_SpanAllColumns)) {
            if (ImGui::IsMouseDoubleClicked(0)) {
                kb.input = k;
                openPopup = true;
            }
        }
        ImGui::TableSetColumnIndex(2);
        ImGui::Text("%s", mapping);
    }

    BindKeys(config, kb, openPopup);
}

static void DrawButtonOptions(Util::Config::Node& config, int selectedGameIndex, bool& exit, bool& saveSettings)
{
    if (ImGui::Button("Load game")) {

        if (selectedGameIndex < 0) {
            ImGui::OpenPopup("Load game");
        }
        else {
            exit = true;
        }
    }

    if (ImGui::BeginPopupModal("Load game", NULL, ImGuiWindowFlags_AlwaysAutoResize)) {

        ImGui::Text("No game selected");
        ImGui::Separator();

        if (ImGui::Button("OK", ImVec2(120, 0))) { 
            ImGui::CloseCurrentPopup(); 
        }

        ImGui::EndPopup();
    }

    ImGui::SameLine();

    if (ImGui::Button("Load Defaults")) {
        ImGui::OpenPopup("Confirm Load");
    }

    if (ImGui::BeginPopupModal("Confirm Load", NULL, ImGuiWindowFlags_AlwaysAutoResize)) {

        ImGui::Text("Are you sure you want to load defaults?");
        ImGui::Separator();

        if (ImGui::Button("Yes", ImVec2(120, 0))) { 
            config = DefaultConfig();
            ImGui::CloseCurrentPopup(); 
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(120, 0))) { 
            ImGui::CloseCurrentPopup(); 
        }

        ImGui::EndPopup();
    }

    ImGui::SameLine();

    if (ImGui::Button("Exit")) {
        ImGui::OpenPopup("Save On Exit");
    }

    if (ImGui::BeginPopupModal("Save On Exit", NULL, ImGuiWindowFlags_AlwaysAutoResize)) {

        ImGui::Text("Save settings upon exit?");
        ImGui::Separator();

        if (ImGui::Button("Yes", ImVec2(120, 0))) {
            selectedGameIndex = -1;
            saveSettings = true;
            exit = true;
            ImGui::CloseCurrentPopup();
        }

        ImGui::SameLine();

        if (ImGui::Button("No", ImVec2(120, 0))) {
            selectedGameIndex = -1;
            saveSettings = false;
            exit = true;
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }

    // (The disabled "Per game settings" placeholder was removed: the top bar
    // only has Load game / Load Defaults / Exit.)
}

static std::shared_ptr<CInputs> GetInputSystem(Util::Config::Node& config, SDL_Window* window)
{
    std::string selectedInputSystem = config["InputSystem"].ValueAs<std::string>();

    std::shared_ptr<CInputSystem> inputSystem;

    if (selectedInputSystem == "sdl")               { inputSystem = std::shared_ptr<CInputSystem>(new CSDLInputSystem(config, false));}
    else if (selectedInputSystem == "sdlgamepad")   { inputSystem = std::shared_ptr<CInputSystem>(new CSDLInputSystem(config, true)); }

#ifdef SUPERMODEL_WIN32
    else if (selectedInputSystem == "dinput")       { inputSystem = std::shared_ptr<CInputSystem>(new CDirectInputSystem(config, window, false, false));}
    else if (selectedInputSystem == "xinput")       { inputSystem = std::shared_ptr<CInputSystem>(new CDirectInputSystem(config, window, false, true)); }
    else if (selectedInputSystem == "rawinput")     { inputSystem = std::shared_ptr<CInputSystem>(new CDirectInputSystem(config, window, true, false)); }
#endif // SUPERMODEL_WIN32

    // initialise 
    if (inputSystem) {
        auto inputs = std::shared_ptr<CInputs>(new CInputs(inputSystem));
        inputs->Initialize();
        inputs->LoadFromConfig(config); 

        int x, y, w, h;
        SDL_GetWindowPosition(window, &x, &y);
        SDL_GL_GetDrawableSize(window, &w, &h);

        inputSystem->SetDisplayGeom(x, y, w, h);
        return inputs;
    }

    return nullptr;
}

static bool RomZipExists(const std::string& name)
{
    std::error_code ec;
    return std::filesystem::is_regular_file(std::filesystem::path("ROMs") / (name + ".zip"), ec);
}

// Empty if the game can be started, otherwise the zip file that is missing.
static std::string MissingRomZip(const Game& game, const std::set<std::string>& installed)
{
    if (!installed.count(game.name)) {
        return game.name + ".zip";
    }
    if (!game.parent.empty() && !installed.count(game.parent)) {
        return game.parent + ".zip (parent set of " + game.name + ")";
    }
    return {};
}

// Config::Node::Set() replaces the value, which drops the value range the
// settings tabs use to draw the control: keep it.
template <typename T>
static void SetKeepingRange(Util::Config::Node& config, const char* key, const T& value)
{
    std::shared_ptr<Util::ValueRange> range;
    if (Util::Config::Node* node = config.TryGet(key)) {
        if (auto v = node->GetValue())
            range = v->GetValueRange();
    }
    config.Set(key, value);
    if (range) {
        if (Util::Config::Node* node = config.TryGet(key)) {
            if (auto v = node->GetValue())
                v->SetValueRange(range);
        }
    }
}

// Resolution presets: the window size is what the 3D scene is drawn at; the
// Switch scales the window to the whole screen. A 16:9 window keeps the 4:3
// game area in proportion (black bars at the sides).
struct ResolutionPreset { const char* label; bool fullScreen; unsigned x, y; };
static const ResolutionPreset s_resolutionPresets[] = {
#ifdef __SWITCH2__
    { "1920x1080 (sharpest)",             true,  1920, 1080 },
    { "1600x900",                         false, 1600, 900 },
    { "1280x720 (default)",               true,  1280, 720 },
#else
    { "1280x720 (best quality)",          true,  1280, 720 },
#endif
    { "960x540 (faster, 3D at 720x540)",  false,  960, 540 },
    { "854x480 (fastest, 3D at 640x480)", false,  854, 480 },
};

static void DrawResolutionPreset(Util::Config::Node& config)
{
    const unsigned x = config["XResolution"].ValueAs<unsigned>();
    const unsigned y = config["YResolution"].ValueAs<unsigned>();
    const int count = (int)(sizeof(s_resolutionPresets) / sizeof(s_resolutionPresets[0]));
    int current = -1;
    for (int i = 0; i < count; i++) {
        if (s_resolutionPresets[i].x == x && s_resolutionPresets[i].y == y)
            current = i;
    }

    char other[64];
    snprintf(other, sizeof(other), "%ux%u (custom)", x, y);
    const char* preview = current >= 0 ? s_resolutionPresets[current].label : other;

#ifdef __SWITCH2__
    std::vector<const char*> names;
    for (const auto& preset : s_resolutionPresets)
        names.push_back(preset.label);
    if (current < 0) {
        current = count;
        names.push_back(other);
    }
    if (Rows::Choice("Resolution", &current, names.data(), int(names.size()), "Of the whole picture. The console enlarges it to the screen.") && current < count) {
        SetKeepingRange(config, "FullScreen", s_resolutionPresets[current].fullScreen);
        SetKeepingRange(config, "XResolution", s_resolutionPresets[current].x);
        SetKeepingRange(config, "YResolution", s_resolutionPresets[current].y);
    }
    (void)preview;
#else
    ImGui::SetNextItemWidth(ImGui::CalcTextSize("960x540 (faster, 3D at 720x540)").x + 60.0f);
    if (ImGui::BeginCombo("Resolution", preview)) {
        for (int i = 0; i < count; i++) {
            if (ImGui::Selectable(s_resolutionPresets[i].label, i == current)) {
                SetKeepingRange(config, "FullScreen", s_resolutionPresets[i].fullScreen);
                SetKeepingRange(config, "XResolution", s_resolutionPresets[i].x);
                SetKeepingRange(config, "YResolution", s_resolutionPresets[i].y);
            }
            if (i == current)
                ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }
#endif
}

// "Load Defaults". On the Switch the defaults are the Supermodel.ini bundled
// in the .nro (Joy-Con controls, sdlgamepad, resolution...) over the built-in
// ones; the built-in ones alone would leave keyboard controls.
static void LoadDefaultSettings(Util::Config::Node& config)
{
#ifdef __SWITCH__
    const char* tmp = "Config/Supermodel.default.ini";
    if (SwitchCopyBundledConfig(tmp)) {
        Util::Config::Node bundled("Global");
        Util::Config::Node merged("Global");
        Util::Config::FromINIFile(&bundled, tmp);
        std::remove(tmp);
        Util::Config::MergeINISections(&merged, DefaultConfig(), bundled);
        config = merged;
        return;
    }
#endif
    config = DefaultConfig();
}

#ifndef __SWITCH2__         // in the advanced settings there
// PowerPC frequency: automatic (each board's real speed) or one of the boards' speeds.
struct FrequencyPreset { const char* label; unsigned mhz; };
static const FrequencyPreset s_frequencyPresets[] = {
    { "Auto (each game at its board's speed)",               0 },
    { "66 MHz (Step 1.0: Virtua Fighter 3, Scud Race)",     66 },
    { "100 MHz (Step 1.5: Le Mans 24, Virtua Fighter 3 tb)", 100 },
    { "166 MHz (Step 2.x: Daytona 2, Sega Rally 2)",        166 },
};

static void DrawPowerPCFrequency(Util::Config::Node& config)
{
    const unsigned mhz = config["PowerPCFrequency"].ValueAsDefault<unsigned>(0);
    const int count = (int)(sizeof(s_frequencyPresets) / sizeof(s_frequencyPresets[0]));
    int current = -1;
    for (int i = 0; i < count; i++) {
        if (s_frequencyPresets[i].mhz == mhz)
            current = i;
    }

    char other[64];
    snprintf(other, sizeof(other), "%u MHz (custom)", mhz);
    const char* preview = current >= 0 ? s_frequencyPresets[current].label : other;

    ImGui::SetNextItemWidth(ImGui::CalcTextSize(s_frequencyPresets[2].label).x + 60.0f);
    if (ImGui::BeginCombo("PowerPC frequency", preview)) {
        for (int i = 0; i < count; i++) {
            if (ImGui::Selectable(s_frequencyPresets[i].label, i == current))
                SetKeepingRange(config, "PowerPCFrequency", s_frequencyPresets[i].mhz);
            if (i == current)
                ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }
}
#endif

#ifdef __SWITCH__
// Header of the game list: the app logo and the "(+) Settings" hint. The logo
// is only read from inside the .nro (RomFS, from Assets/logo.bmp in the
// project; any size, 32-bit BMP for transparency, scaled to the header
// height). Without it the title is written instead.
// Model3NX2: Switch2/logo.bmp has three strips of the same size, one above the
// other: MODEL and NX2, the 3, and a 3 made of pixels. All are white, and get
// their colours from the look and the accent (Themes::Logo()).
static const char* kLogoPath = "romfs:/Assets/logo.bmp";
static GLuint s_logoTexture = 0;
static int s_logoWidth = 0, s_logoHeight = 0;
static bool s_logoTried = false;

static void LoadLogo()
{
    s_logoTried = true;
    std::vector<unsigned char> file;
    if (!SwitchReadRomfsFile(kLogoPath, file))
        return;
    SDL_Surface* bmp = SDL_LoadBMP_RW(SDL_RWFromConstMem(file.data(), (int)file.size()), 1);
    if (!bmp)
        return;
    SDL_Surface* rgba = SDL_ConvertSurfaceFormat(bmp, SDL_PIXELFORMAT_ABGR8888, 0);  // R,G,B,A bytes
    SDL_FreeSurface(bmp);
    if (!rgba)
        return;

    glGenTextures(1, &s_logoTexture);
    glBindTexture(GL_TEXTURE_2D, s_logoTexture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, rgba->pitch / 4);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, rgba->w, rgba->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba->pixels);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glBindTexture(GL_TEXTURE_2D, 0);
    s_logoWidth = rgba->w;
    s_logoHeight = rgba->h;
    SDL_FreeSurface(rgba);
}

static void FreeLogo()
{
    if (s_logoTexture)
        glDeleteTextures(1, &s_logoTexture);
    s_logoTexture = 0;
    s_logoTried = false;
}

static std::string s_coverGame, s_coverParent;    // game under the list cursor

#ifndef __SWITCH2__
// Game covers, provided by the player: Covers/<ROM set>.png (or .jpg/.jpeg)
// on the SD card, e.g. Covers/daytona2.png. A clone without its own cover
// uses its parent's. None are included with the program.
struct Cover {
    GLuint texture = 0;     // 0: no cover for this set
    int width = 0, height = 0;
};
static std::map<std::string, Cover> s_covers;     // tried sets (with or without a cover)
static std::deque<std::string> s_coverOrder;      // loaded textures, oldest first
static const size_t kMaxCoverTextures = 12;

static Cover LoadCover(const std::string& set)
{
    Cover cover;
    for (const char* ext : { ".png", ".jpg", ".jpeg", ".PNG", ".JPG" }) {
        const std::string path = std::string(SWITCH_SUPERMODEL_ROOT "/Covers/") + set + ext;
        int w, h, n;
        unsigned char* pixels = stbi_load(path.c_str(), &w, &h, &n, 4);
        if (!pixels)
            continue;

        // Halve big pictures (box filter) so a cover stays a few MB at most.
        while (w > 1024 || h > 1024) {
            const int nw = w / 2, nh = h / 2;
            for (int y = 0; y < nh; y++) {
                for (int x = 0; x < nw; x++) {
                    const unsigned char* a = pixels + ((2 * y) * w + 2 * x) * 4;
                    const unsigned char* b = a + w * 4;
                    unsigned char* d = pixels + (y * nw + x) * 4;
                    for (int c = 0; c < 4; c++)
                        d[c] = (unsigned char)((a[c] + a[c + 4] + b[c] + b[c + 4] + 2) / 4);
                }
            }
            w = nw; h = nh;
        }

        glGenTextures(1, &cover.texture);
        glBindTexture(GL_TEXTURE_2D, cover.texture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glBindTexture(GL_TEXTURE_2D, 0);
        stbi_image_free(pixels);
        cover.width = w;
        cover.height = h;
        break;
    }
    return cover;
}

static const Cover& GetCover(const std::string& set)
{
    auto it = s_covers.find(set);
    if (it != s_covers.end())
        return it->second;

    // Keep a few textures loaded, so going back up the list is instant.
    Cover cover = LoadCover(set);
    if (cover.texture) {
        s_coverOrder.push_back(set);
        if (s_coverOrder.size() > kMaxCoverTextures) {
            auto old = s_covers.find(s_coverOrder.front());
            if (old != s_covers.end()) {
                glDeleteTextures(1, &old->second.texture);
                s_covers.erase(old);    // tried again if it comes back
            }
            s_coverOrder.pop_front();
        }
    }
    return s_covers[set] = cover;
}

static void FreeCovers()
{
    for (auto& c : s_covers) {
        if (c.second.texture)
            glDeleteTextures(1, &c.second.texture);
    }
    s_covers.clear();
    s_coverOrder.clear();
}
#endif

#ifdef __SWITCH2__
// Covers with the title of a game, as romM2NX puts them there, get the name the
// list looks for
static const std::map<std::string, Game>* s_allGames = nullptr;
static CoverNames::Result s_coverNames;

static void RenameCovers(const Util::Config::Node& config, const std::set<std::string>& installed)
{
    s_coverNames = CoverNames::Result();
    if (!s_allGames || !config[CoverNames::kSetting].ValueAsDefault<bool>(true))
        return;
    Covers::Stop();         // none may be open; the list reads them again
    s_coverNames = CoverNames::Rename(SWITCH_SUPERMODEL_ROOT "/Covers", *s_allGames, installed);
}

static void DrawCoverSetting(Util::Config::Node& config, const std::set<std::string>& installed)
{
    bool on = config[CoverNames::kSetting].ValueAsDefault<bool>(true);
    const auto count = [](size_t n, const char* one, const char* more) { return std::to_string(n) + (n == 1 ? one : more); };
    std::string text = "Dirt Devils.png becomes dirtdvls.png, so that the game list finds it.";
    if (on && s_coverNames.renamed)
        text = count(size_t(s_coverNames.renamed), " cover has", " covers have") + " a new name.";
    if (on && !s_coverNames.failed.empty())
        text += " " + count(s_coverNames.failed.size(), " could not be renamed.", " could not be renamed.");
    if (on && !s_coverNames.webp.empty())
        text += " " + s_coverNames.webp[0] + (s_coverNames.webp.size() > 1 ? " and others are" : " is") + " WebP: only PNG and JPEG can be shown.";
    if (on && !s_coverNames.unknown.empty())
        text += " No game found for " + s_coverNames.unknown[0] + (s_coverNames.unknown.size() > 1 ? " and " + count(s_coverNames.unknown.size() - 1, " other.", " others.") : ".");
    if (Rows::Switch("Rename covers from romM2NX", &on, text.c_str())) {
        config.Get(CoverNames::kSetting).SetValue(on);
        RenameCovers(config, installed);
    }
}
#endif

#ifndef __SWITCH2__
static void DrawCoverPanel(const ImVec2& size)
{
    ImGui::BeginChild("Cover", size, true, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoNav);
    const ImVec2 avail = ImGui::GetContentRegionAvail();

    const Cover* cover = nullptr;
    if (!s_coverGame.empty()) {
        cover = &GetCover(s_coverGame);
        if (!cover->texture && !s_coverParent.empty())
            cover = &GetCover(s_coverParent);
    }

    if (cover && cover->texture) {
        // Fit the cover in the panel, keeping its proportions, centred
        float w = avail.x;
        float h = w * float(cover->height) / float(cover->width);
        if (h > avail.y) { h = avail.y; w = h * float(cover->width) / float(cover->height); }
        ImGui::SetCursorPos(ImVec2(ImGui::GetCursorPosX() + (avail.x - w) * 0.5f, ImGui::GetCursorPosY() + (avail.y - h) * 0.5f));
        ImGui::Image((ImTextureID)(intptr_t)cover->texture, ImVec2(w, h));
    }
    else if (!s_coverGame.empty()) {
        const char* text = "No cover";
        const std::string hint = "Covers/" + s_coverGame + ".png";
        const float lineH = ImGui::GetTextLineHeightWithSpacing();
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (avail.y - lineH * 2.0f) * 0.5f);
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (avail.x - ImGui::CalcTextSize(text).x) * 0.5f);
        ImGui::TextDisabled("%s", text);
        ImGui::SetCursorPosX(ImGui::GetStyle().WindowPadding.x + std::max(0.0f, (avail.x - ImGui::CalcTextSize(hint.c_str()).x) * 0.5f));
        ImGui::TextDisabled("%s", hint.c_str());
    }
    ImGui::EndChild();
}
#endif

#ifdef __SWITCH2__
static bool s_quitProgram = false;      // (-) pressed in the game list
static bool s_checkRoms = false;         // the hint for it was tapped
static bool s_restart = false;          // and start again: a new version is installed
static bool s_aimTestRunning = false;   // the Controller tab is reading the sensors

static void DrawControllerTab(Util::Config::Node& config)
{
    if (!s_aimTestRunning) {
        SwitchAim::Configure(ReadGunAimSettings(config));
        s_aimTestRunning = true;
    }
    SwitchAim::Update();

    ControllerTab::AimTest test[2];
    for (int i = 0; i < 2; i++) {
        // L and R go to the next tab here, so the aim is centered with a stick
        if (SwitchPads::Get(i).down & (PadLayout::StickL | PadLayout::StickR))
            SwitchAim::Center(i);
        test[i].connected = SwitchPads::Get(i).connected;
        test[i].status = SwitchAim::Status(i);
        if (!SwitchAim::Get(i, test[i].x, test[i].y))
            SwitchAim::StickPosition(i, test[i].x, test[i].y);
    }
    static ControllerTab::Calibration calibration;
    const SwitchAim::Calibration state = SwitchAim::CalibrationState();
    if (state == SwitchAim::Calibration::Finished || state == SwitchAim::Calibration::Failed) {
        const auto zeros = SwitchAim::EndCalibration();
        for (const auto& zero : zeros)
            GameSettings::SetText(zero.first, zero.second, config);
        GameSettings::TakeChanges();        // these settings are saved as a whole
        calibration.result = zeros.empty() ? "It was not still long enough. Nothing has changed."
                         : calibration.joyCon ? "Calibrated. Now point at the middle of the screen and press the stick in."
                                              : "Calibrated. Hold it as you play and press a stick in.";
        SwitchAim::Configure(ReadGunAimSettings(config));
    }
    calibration.running = SwitchAim::CalibrationState() == SwitchAim::Calibration::Running;
    calibration.possible = SwitchAim::CanCalibrate();
    calibration.handheld = SwitchAim::InHandheld(0) || SwitchAim::InHandheld(1);
    calibration.joyCon = SwitchAim::LikeRemote(0) || SwitchAim::LikeRemote(1);
    for (int i = 0; i < 2; i++)
        calibration.progress[i] = SwitchAim::CalibrationProgress(i);
    calibration.start = calibration.stop = false;
    if (ControllerTab::Draw(config, test, calibration))
        SwitchAim::Configure(ReadGunAimSettings(config));
    if (calibration.start)
        SwitchAim::StartCalibration();
    if (calibration.stop) {
        SwitchAim::EndCalibration();
        calibration.result.clear();
    }
}

static void DrawButtonsTab(Util::Config::Node& config)
{
    const PadLayout::Group group = ButtonsTab::ShownGroup();

    static const char* const holds[] = { "pair or Pro Controller", "left Joy-Con", "right Joy-Con" };
    std::string players[2];
    for (int i = 0; i < 2; i++) {
        const SwitchPads::View& view = SwitchPads::Get(i);
        if (!view.connected || (i == 1 && !PadLayout::ForTwo(group))) {
            players[i] = view.connected ? "not used" : "no controller";
            continue;
        }
        players[i] = holds[view.hold];
        for (int a = 0; a < PadLayout::ActionCount; a++) {
            if (GameButtons::Held(i, a))
                players[i] += std::string("\n   ") + PadLayout::Info(a).label;
        }
    }

    ButtonsTab::Draw(config, SwitchPads::AnyHeld(), players);

    // While a button is being chosen it must not move or press the menu
    ImGuiIO& io = ImGui::GetIO();
    if (ButtonsTab::Choosing())
        io.ConfigFlags &= ~ImGuiConfigFlags_NavEnableGamepad;
    else
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
}

// B, which does not close a question by itself
static bool BackPressed()
{
    return MenuPads::Get().back || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
}

static void DrawGeneralTab(Util::Config::Node& config, const std::set<std::string>& installed, bool& onlyInstalled, int& selectedGameIndex)
{
    Rows::Heading("Game list");
    const std::string found = std::to_string(installed.size()) + (installed.size() == 1 ? " game" : " games") + " found in the ROMs folder.";
    if (Rows::Switch("Only the games on the SD card", &onlyInstalled, found.c_str()))
        selectedGameIndex = -1;     // row numbers refer to the other list now
    DrawCoverSetting(config, installed);

    Rows::Heading("Two consoles");
    GameShare::DrawSetting(config);

    Rows::Heading("During a game");
    bool fps = config["ShowFPSOnScreen"].ValueAsDefault<bool>(false);
    if (Rows::Switch("Show FPS on screen", &fps))
        SetKeepingRange(config, "ShowFPSOnScreen", fps);

    Rows::Heading("Program");
    UpdateScreen::DrawSettings(config);
    if (Rows::Press("Load the default settings", "", "Everything in these tabs as it came. Covers, saved states and high scores stay."))
        ImGui::OpenPopup("Load the default settings?");
    if (ImGui::BeginPopupModal("Load the default settings?", NULL, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove)) {
        ImGui::TextUnformatted("What you have changed in the settings is lost.");
        ImGui::Spacing();
        if (ImGui::Button("Load them", ImVec2(180.0f, 0.0f))) {
            LoadDefaultSettings(config);
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(180.0f, 0.0f)) || BackPressed())
            ImGui::CloseCurrentPopup();
        ImGui::SetItemDefaultFocus();
        ImGui::EndPopup();
    }
}

static void DrawVideoTab(Util::Config::Node& config)
{
    // One list that scrolls. With the advanced settings there are lines below
    // it, for what the setting under the cursor is about.
    ImGui::BeginChild("VideoList", ImVec2(0.0f, -PlayOptions::HelpHeight(config)), ImGuiChildFlags_NavFlattened);
    MenuPads::ScrollAtEdges();
    PlayOptions::Draw(config);
    ImGui::BeginDisabled(GamePresets::Graphics(config));
    DrawResolutionPreset(config);
    ImGui::EndDisabled();
    PlayOptions::DrawSpeed(config);
    PlayOptions::DrawAdvanced(config);
    ImGui::EndChild();
    PlayOptions::DrawHelp(config);
}

static void DrawAudioTab(Util::Config::Node& config)
{
    const auto Check = [&config](const char* key, const char* label, bool normal, const char* about = nullptr) {
        bool value = config[key].ValueAsDefault<bool>(normal);
        if (Rows::Switch(label, &value, about))
            SetKeepingRange(config, key, value);
    };
    const auto Percent = [&config](const char* key, const char* label, const char* about) {
        int value = config[key].ValueAsDefault<int>(100);
        if (Rows::Slider(label, &value, 0, 200, "%d%%", about))
            SetKeepingRange(config, key, value);
    };
    const auto Balance = [&config](const char* key, const char* label, const char* about) {
        float value = config[key].ValueAsDefault<float>(0.0f);
        if (Rows::Slider(label, &value, -100.0f, 100.0f, "%.0f", about))
            SetKeepingRange(config, key, value);
    };

    Rows::Heading("Volume");
    Percent("SoundVolume", "Sound effects", "And the music of games without a music board.");
    Percent("MusicVolume", "Music", "Of the games that have a separate board for it.");

    Rows::Heading("Speakers");
    static const char* const channels[] = { "Mono", "Stereo", "Front and rear" };
    const int now = config["NbSoundChannels"].ValueAsDefault<int>(2);
    int index = now == 1 ? 0 : now == 4 ? 2 : 1;
    if (Rows::Choice("Channels", &index, channels, 3, "Front and rear: as in the big cabinets, for a TV with surround speakers."))
        SetKeepingRange(config, "NbSoundChannels", index == 0 ? 1 : index == 2 ? 4 : 2);
    Check("FlipStereo", "Swap left and right", false);

    if (!config["AdvancedSettings"].ValueAsDefault<bool>(false)) {
        Rows::Note("There is more here with Advanced settings, in the Video tab.");
        return;
    }
    Rows::Heading("Advanced");
    Check("EmulateSound", "Sound board", true, "Sound effects, and the music of many games.");
    Check("EmulateDSB", "Music board", true, "The music of the games that have a separate board for it.");
    Check("LegacySoundDSP", "Older sound core", false, "To try if a game sounds wrong.");
    static const char* const timings[] = { "57.5 a second", "60 a second" };
    int timing = config["SoundFreq"].ValueAsDefault<float>(57.6f) > 59.0f;
    if (Rows::Choice("Sound timing", &timing, timings, 2, "Frames that the sound is made for. The machines had 57.5."))
        SetKeepingRange(config, "SoundFreq", timing ? 60.0f : 57.524160f);
    Balance("BalanceLeftRight", "Balance, left and right", "Above 0: the left side is louder.");
    Balance("BalanceFrontRear", "Balance, front and rear", "Above 0: the front is louder.");
    Balance("Balance", "Balance of the sound board", "Front and rear, inside the machine.");
}

static void StopAimTest()
{
    if (s_aimTestRunning)
        SwitchAim::Stop();
    s_aimTestRunning = false;
}
#endif

#ifdef __SWITCH2__
// The bars at the top and at the bottom of both screens
static const float kTopBar = 72.0f, kBottomBar = 46.0f, kSide = 28.0f, kShadow = 8.0f;

struct Hint { const char* key; std::string text; };

// What the buttons do. Returns the number of the one that was tapped, or -1.
static int DrawBottomBar(const std::vector<Hint>& hints)
{
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 size = ImGui::GetIO().DisplaySize;
    Themes::DrawBar(draw, ImVec2(0.0f, size.y - kBottomBar), size, false);
    const float middle = size.y - kBottomBar * 0.5f, line = ImGui::GetTextLineHeight();
    const bool popup = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);
    int tapped = -1;
    float x = kSide;
    for (size_t i = 0; i < hints.size(); i++) {
        const float start = x;
        if (hints[i].key[0])
            x += Themes::DrawKey(draw, x, middle, hints[i].key) + 8.0f;
        draw->AddText(ImVec2(x, middle - line * 0.5f), Themes::Get32(Themes::Colour::Dim), hints[i].text.c_str());
        x += ImGui::CalcTextSize(hints[i].text.c_str()).x + 26.0f;
        if (!popup && ImGui::IsMouseClicked(0) && ImGui::IsMouseHoveringRect(ImVec2(start, size.y - kBottomBar), ImVec2(x - 13.0f, size.y), false))
            tapped = int(i);
    }
    const char* version = SWITCH_APP_NAME " " SWITCH_APP_VERSION;
    const float at = size.x - kSide - ImGui::CalcTextSize(version).x;
    if (at > x)
        draw->AddText(ImVec2(at, middle - line * 0.5f), Themes::Get32(Themes::Colour::Dim, 0.75f), version);
    return tapped;
}

static void DrawTopBar(const char* right, bool notice)
{
    if (!s_logoTried)
        LoadLogo();
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const float width = ImGui::GetIO().DisplaySize.x, line = ImGui::GetTextLineHeight();
    Themes::DrawBar(draw, ImVec2(0.0f, 0.0f), ImVec2(width, kTopBar), true);
    if (s_logoTexture) {
        constexpr int strips = 3;
        const float h = 46.0f, w = h * float(s_logoWidth * strips) / float(s_logoHeight), y = (kTopBar - h) * 0.5f;
        const Themes::LogoColours logo = Themes::Logo();
        const auto strip = [&](int n, const ImVec4& colour, float moved) {
            draw->AddImage((ImTextureID)(intptr_t)s_logoTexture, ImVec2(kSide + moved, y + moved), ImVec2(kSide + w + moved, y + h + moved),
                           ImVec2(0.0f, float(n) / strips), ImVec2(1.0f, float(n + 1) / strips), ImGui::ColorConvertFloat4ToU32(colour));
        };
        strip(0, logo.letters, 0.0f);
        if (logo.shape == Themes::Three::Shadow)
            strip(1, Themes::Get(Themes::Colour::Text), 3.0f);
        strip(logo.shape == Themes::Three::Pixels ? 2 : 1, logo.three, 0.0f);
    }
    else
        draw->AddText(ImGui::GetFont(), ImGui::GetFontSize() * 1.6f, ImVec2(kSide, kTopBar * 0.5f - line * 0.8f), Themes::Get32(Themes::Colour::Text), SWITCH_APP_NAME);
    draw->AddText(ImVec2(width - kSide - ImGui::CalcTextSize(right).x, (kTopBar - line) * 0.5f),
                  Themes::Get32(notice ? Themes::Colour::Warn : Themes::Colour::Dim), right);
}

// The tabs of the settings, with L and R at the ends. Returns the tab that was
// tapped, or -1.
static int DrawTabs(const char* const* names, int count, int current)
{
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const float width = ImGui::GetIO().DisplaySize.x, line = ImGui::GetTextLineHeight();
    Themes::DrawBar(draw, ImVec2(0.0f, 0.0f), ImVec2(width, kTopBar), true);
    const float middle = kTopBar * 0.5f, key = Themes::KeyWidth("L");
    Themes::DrawKey(draw, kSide, middle, "L");
    Themes::DrawKey(draw, width - kSide - Themes::KeyWidth("R"), middle, "R");

    // What is left is shared out, so that the space between the names is even
    const float left = kSide + key + 14.0f, right = width - left;
    float names_width = 0.0f;
    for (int i = 0; i < count; i++)
        names_width += ImGui::CalcTextSize(names[i]).x;
    const float pad = std::max((right - left - names_width) / float(count * 2), 2.0f);
    const bool popup = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);
    int tapped = -1;
    float x = left;
    for (int i = 0; i < count; i++) {
        const float w = ImGui::CalcTextSize(names[i]).x + pad * 2.0f;
        const ImVec2 p(x + 2.0f, middle - 20.0f), q(x + w - 2.0f, middle + 20.0f);
        if (i == current)
            Themes::DrawSelected(draw, p, q);
        draw->AddText(ImVec2(x + pad, middle - line * 0.5f), Themes::Get32(i == current ? Themes::Colour::OnAccent : Themes::Colour::Dim), names[i]);
        if (!popup && ImGui::IsMouseClicked(0) && ImGui::IsMouseHoveringRect(p, q, false))
            tapped = i;
        x += w;
    }
    return tapped;
}

// A part of the screen with a panel behind it
static bool BeginPanel(const char* name, const ImVec2& size, const ImVec2& padding, ImGuiWindowFlags flags = 0)
{
    const ImVec2 p = ImGui::GetCursorScreenPos();
    Themes::DrawPanel(ImGui::GetWindowDrawList(), p, ImVec2(p.x + size.x, p.y + size.y));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, padding);
    const bool open = ImGui::BeginChild(name, size, ImGuiChildFlags_AlwaysUseWindowPadding, flags);
    ImGui::PopStyleVar();
    MenuPads::ScrollAtEdges();
    return open;
}
#else
static void DrawHeader(bool& toggleSettings, bool minusQuits)
{
    if (!s_logoTried)
        LoadLogo();

    // Logo, centred
    const float headerHeight = 130.0f;
    ImGui::BeginChild("Header", ImVec2(0.0f, headerHeight), false, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoNav);
    const float avail = ImGui::GetContentRegionAvail().x;

    if (s_logoTexture) {
        // Fit the logo in the header, keeping its proportions
        const float maxW = avail * 0.9f;
        float h = headerHeight - 10.0f;
        float w = h * float(s_logoWidth) / float(s_logoHeight);
        if (w > maxW) { w = maxW; h = w * float(s_logoHeight) / float(s_logoWidth); }
        ImGui::SetCursorPos(ImVec2(ImGui::GetCursorPosX() + (avail - w) * 0.5f, (headerHeight - h) * 0.5f));
        ImGui::Image((ImTextureID)(intptr_t)s_logoTexture, ImVec2(w, h));
    }
    else {
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 2.0f);
        const ImVec2 size = ImGui::CalcTextSize(SWITCH_APP_NAME);
        ImGui::SetCursorPos(ImVec2(ImGui::GetCursorPosX() + (avail - size.x) * 0.5f, (headerHeight - size.y) * 0.5f));
        ImGui::TextUnformatted(SWITCH_APP_NAME);
        ImGui::PopFont();
    }
    ImGui::EndChild();

#ifdef __SWITCH2__
    // A new version, on the left of the same line
    const std::string update = UpdateScreen::Hint();
    if (!update.empty()) {
        ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.3f, 1.0f), "%s", update.c_str());
        if (ImGui::IsItemClicked())
            UpdateScreen::Open();
        ImGui::SameLine();
    }
#endif
    // Separate text line under the logo, on the right
#ifdef __SWITCH2__
    const char* check = "(R) Check games";
    const float gap = ImGui::CalcTextSize("    ").x;
#endif
    const char* hint = minusQuits ? "(-) Quit    (+) Settings" : "(+) Settings";
#ifdef __SWITCH2__
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize(hint).x - ImGui::CalcTextSize(check).x - gap);
    ImGui::TextDisabled("%s", check);
    if (ImGui::IsItemClicked())
        s_checkRoms = true;
    ImGui::SameLine();
#endif
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize(hint).x);
    ImGui::TextDisabled("%s", hint);
    if (ImGui::IsItemClicked())
        toggleSettings = true;
}
#endif
#endif

#ifdef __SWITCH__
static void DrawCredits()
{
#ifndef __SWITCH2__          // there the tab itself scrolls
    ImGui::BeginChild("CreditsText", ImVec2(0.0f, 0.0f), false);
#endif

    ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.5f);
    ImGui::TextUnformatted(SWITCH_APP_NAME " " SWITCH_APP_VERSION);
    ImGui::PopFont();
#ifdef __SWITCH2__
    ImGui::TextUnformatted("Nintendo Switch 2 port by porkchopkiller, developed with AI assistance (Claude)");
    ImGui::TextUnformatted("Modified from SuperModel NX 1.5.3, December 2026");
#else
    ImGui::TextUnformatted("Nintendo Switch fork created by ToniiSound");
#endif

    ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();
    ImGui::TextDisabled("Based on");
#ifdef __SWITCH2__
    ImGui::BulletText("SuperModel NX - Nintendo Switch fork by ToniiSound, with improvements by Thorhax");
    ImGui::Indent();
    ImGui::TextWrapped("The Switch front end, menus and recompiler work this port starts from. "
                       "github.com/toniisound/supermodel-nx");
    ImGui::Unindent();
#endif
    ImGui::BulletText("Supermodel - A Sega Model 3 Arcade Emulator");
    ImGui::Indent();
    ImGui::TextWrapped("Copyright 2003-2025 The Supermodel Team (Bart Trzynadlowski, Nik Henson, "
                       "Ian Curtis and contributors). supermodel3.com");
    ImGui::Unindent();
#ifdef __SWITCH2__
    ImGui::BulletText("MAME");
    ImGui::Indent();
    ImGui::TextWrapped("Supermodel's emulation of the Sega Model 2 is based on code of MAME by Olivier Galibert, "
                       "R. Belmont, ElSemi, Ville Linde, Aaron Giles and others.");
    ImGui::Unindent();
#endif
    ImGui::BulletText("Libretro-Supermodel");
    ImGui::Indent();
    ImGui::TextWrapped("libretro and sgiannop/Libretro-Supermodel: modernized code base and the "
                       "ARM64 PowerPC recompiler this fork is built on.");
    ImGui::Unindent();

    ImGui::Spacing();
    ImGui::TextDisabled("Libraries and tools");
    ImGui::BulletText("devkitPro and libnx (Switch homebrew toolchain and library)");
#ifdef __SWITCH2__
    ImGui::BulletText("ouncebrew: libounce, OunceVK and libkaihen (Switch 2 homebrew)");
    ImGui::BulletText("ovrclock by Rodpad: the idea behind the docked boost");
    ImGui::BulletText("PPSSPP for Switch 2 by XITRIX: the idea of two copies of an emulator for GameShare");
    ImGui::BulletText("romM2NX by porkchopkiller: the looks and colors of the menus");
#endif
    ImGui::BulletText("SDL2, Mesa (OpenGL), glad");
    ImGui::BulletText("Dear ImGui by Omar Cornut");
    ImGui::BulletText("Musashi 68000 core by Karl Stenerud");
#ifdef __SWITCH2__
    ImGui::BulletText("ymfm by Aaron Giles (sound chip of the Model 2)");
#endif
    ImGui::BulletText("zlib and minizip");
#ifdef __SWITCH2__
    ImGui::BulletText("curl by Daniel Stenberg and others (updates)");
#endif
    ImGui::BulletText("stb_image by Sean Barrett (game covers)");
#ifndef __SWITCH2__
    ImGui::BulletText("Logo set in Bungee Inline by David Jonathan Ross (SIL Open Font License)");
#endif

    ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();
    ImGui::TextWrapped("Free software distributed under the GNU General Public License, version 3 "
                       "or later, with no warranty. Its source code is available under the same license.");
    ImGui::TextWrapped("Sega, Model 2, Model 3 and the game titles are trademarks of their owners. No ROMs are "
                       "included; use only games you own.");

#ifndef __SWITCH2__
    ImGui::EndChild();
#endif
}
#endif

static Game GetGame(const std::map<std::string, Game>& games, int selectedGameIndex)
{
    Game game;

    if (selectedGameIndex >= 0) {

        int index = 0;
        for (const auto& g : games) {
            if (index == selectedGameIndex) {
                game = g.second;
                break;
            }
            index++;
        }
    }

    return game;
}

#ifdef __SWITCH2__
static std::string AboutGame(const Game& game)
{
    std::string text = game.manufacturer;
    if (game.year)
        text += (text.empty() ? "" : ", ") + std::to_string(game.year);
    return text;
}

// Text that ends in "..." where it does not fit
static void TextUpTo(ImDrawList* draw, const ImVec2& p, float right, ImU32 colour, const std::string& text, float size)
{
    ImFont* font = ImGui::GetFont();
    std::string shown = text;
    while (!shown.empty() && p.x + font->CalcTextSizeA(size, FLT_MAX, 0.0f, (shown.size() < text.size() ? shown + "..." : shown).c_str()).x > right) {
        do shown.pop_back();
        while (!shown.empty() && (shown.back() & 0xc0) == 0x80);
    }
    if (shown.size() < text.size())
        shown += "...";
    draw->AddText(font, size, p, colour, shown.c_str());
}

// What kind of game it is, in a word or two
static const char* KindOfGame(const Game& game)
{
    static const char* const names[] = { "Shooting", "Driving", "Fighting", "Soccer", "Brawler", "Twin sticks", "Fishing", "Skiing", "Handcar" };
    static_assert(sizeof(names) / sizeof(names[0]) == PadLayout::GroupCount, "one for each group");
    // Those that are played with the controls of another kind
    static const struct { const char *game, *kind; } own[] = {
        { "airwlkrs", "Basketball" }, { "dynabb", "Baseball" }, { "dynabb97", "Baseball" }, { "hpyagu98", "Baseball" },
        { "dynamcop", "Brawler" }, { "zerogun", "Shoot 'em up" }, { "pltkids", "Shoot 'em up" }, { "rascot2", "Horse racing" },
        { "topskatr", "Skating" }, { "segawski", "Water skiing" }, { "skytargt", "Flying" }, { "desert", "Tank" }
    };
    for (const auto& o : own) {
        if (GameButtons::Is(game, o.game))
            return o.kind;
    }
    const PadLayout::Group group = GameButtons::GroupOf(game);
    return group < PadLayout::GroupCount ? names[group] : "";
}

// What is special about it on this console, for the panel on the right
static std::vector<std::string> Features(const Game& game)
{
    std::vector<std::string> features;
    const PadLayout::Group group = GameButtons::GroupOf(game);
    if (group < PadLayout::GroupCount)
        features.push_back(KindOfGame(game));
    if (game.inputs & (Game::INPUT_GUN1 | Game::INPUT_ANALOG_GUN1))
        features.push_back("Gyro aiming");
    if (game.inputs & (Game::INPUT_GUN2 | Game::INPUT_ANALOG_GUN2 | Game::INPUT_FIGHTING | Game::INPUT_SOCCER | Game::INPUT_MAGTRUCK) &&
        group != PadLayout::Driving && group != PadLayout::Ski)
        features.push_back("2 players");
    if (GameShare::CanLink(game))
        features.push_back("GameShare");
    return features;
}

// Short texts in boxes with round ends. Returns the height they take; draw may
// be null.
static float DrawFeatures(ImDrawList* draw, const ImVec2& at, float width, const std::vector<std::string>& features, float size)
{
    const float height = std::floor(size * 1.55f), space = std::floor(size * 0.4f), pad = std::floor(size * 0.65f);
    ImFont* font = ImGui::GetFont();
    float x = at.x, y = at.y;
    for (const std::string& text : features) {
        const float w = std::ceil(font->CalcTextSizeA(size, FLT_MAX, 0.0f, text.c_str()).x) + pad * 2.0f;
        if (x > at.x && x + w > at.x + width) {
            x = at.x;
            y += height + space;
        }
        if (draw) {
            const float corner = std::min(Themes::Rounding() * 1.5f, height * 0.5f);
            const ImVec2 q(x + w, y + height);
            draw->AddRectFilled(ImVec2(x, y), q, Themes::Get32(Themes::Colour::Text, 0.09f), corner);
            draw->AddText(font, size, ImVec2(x + pad, y + (height - size) * 0.5f), Themes::Get32(Themes::Colour::Text, 0.9f), text.c_str());
        }
        x += w + space;
    }
    return features.empty() ? 0.0f : y + height - at.y;
}

// The small cover of a game, or its first letter
static void DrawSmallCover(ImDrawList* draw, const Game& game, const ImVec2& p, const ImVec2& q, bool selected, bool missing)
{
    const Covers::Picture* cover = Covers::Small(game.name);
    if (cover && !cover->texture && !game.parent.empty())
        cover = Covers::Small(game.parent);
    const float corner = std::min(Themes::Rounding(), 6.0f);
    if (cover && cover->texture) {
        draw->AddImageRounded((ImTextureID)(intptr_t)cover->texture, p, q, ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, missing ? 110 : 255), corner);
        return;
    }
    const Themes::Colour ink = selected ? Themes::Colour::OnAccent : Themes::Colour::Dim;
    draw->AddRectFilled(p, q, Themes::Get32(selected ? Themes::Colour::OnAccent : Themes::Colour::Text, selected ? 0.16f : 0.07f), corner);
    if (!cover || game.title.empty())       // still being read
        return;
    const char letter[2] = { game.title[0], 0 };
    const ImVec2 size = ImGui::CalcTextSize(letter);
    draw->AddText(ImVec2(std::floor((p.x + q.x - size.x) * 0.5f), std::floor((p.y + q.y - size.y) * 0.5f)), Themes::Get32(ink, 0.8f), letter);
}

// List on the left, the game under the cursor on the right
static void DrawGameList(const std::map<std::string, Game>& games, const std::set<std::string>& installed, int& selectedGameIndex, bool& exit, bool focus)
{
    const ImVec2 area(ImGui::GetContentRegionAvail().x - kShadow, ImGui::GetContentRegionAvail().y - kShadow);
    const float gap = 18.0f, coverWidth = std::floor(area.x * 0.31f), rowHeight = 56.0f;
    const Game* under = nullptr;

    if (!s_coverGame.empty() && !games.count(s_coverGame)) {     // the other list is shown now
        bool there = false;
        for (const auto& g : games)
            there |= g.second.name == s_coverGame;
        if (!there)
            s_coverGame.clear();
    }

    BeginPanel("TableRegion", ImVec2(area.x - coverWidth - gap, area.y), ImVec2(8.0f, 8.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 2.0f));
    for (const ImGuiCol colour : { ImGuiCol_Header, ImGuiCol_HeaderHovered, ImGuiCol_HeaderActive, ImGuiCol_NavCursor })
        ImGui::PushStyleColor(colour, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const float line = ImGui::GetFontSize(), small_line = line * 0.8f;
    const std::string current = s_coverGame;
    if (games.empty()) {
        ImGui::Spacing();
        ImGui::TextWrapped("No games found. Copy them as .zip files to switch/model3nx2/ROMs on the SD card.");
    }
    int row = 0;
    for (const auto& g : games) {
        const Game& game = g.second;
        const bool missing = !installed.count(game.name);
        const ImVec2 p = ImGui::GetCursorScreenPos(), q(p.x + ImGui::GetContentRegionAvail().x, p.y + rowHeight);

        // Put the cursor on the game it was on last, or on the first one
        if (focus && (current.empty() ? row == 0 : game.name == current))
            ImGui::SetKeyboardFocusHere();
        if (ImGui::Selectable(("##" + game.name).c_str(), false, 0, ImVec2(0.0f, rowHeight))) {
            exit = true;            // choosing a game (A) starts it straight away
            selectedGameIndex = row;
        }
        const bool pointed = ImGui::IsItemHovered();
        if (pointed && MenuPads::Get().pointing)    // the stick goes on from there
            ImGui::SetFocusID(ImGui::GetItemID(), ImGui::GetCurrentWindow());
        if ((ImGui::IsItemFocused() && !MenuPads::Get().pointing) || pointed || (s_coverGame.empty() && row == 0)) {
            s_coverGame = game.name;
            s_coverParent = game.parent;
        }
        const bool selected = game.name == (current.empty() ? s_coverGame : current);
        if (game.name == s_coverGame)
            under = &game;
        if (ImGui::IsItemVisible()) {
            if (selected)
                Themes::DrawSelected(draw, p, q);
            using Themes::Colour;
            const ImU32 title = Themes::Get32(selected ? Colour::OnAccent : missing ? Colour::Dim : Colour::Text);
            const ImU32 detail = Themes::Get32(selected ? Colour::OnAccent : Colour::Dim, selected ? 0.8f : missing ? 0.7f : 1.0f);
            const float top = p.y + (rowHeight - line - small_line - 3.0f) * 0.5f;
            const float coverHeight = rowHeight - 10.0f, left = p.x + 7.0f + coverHeight * Covers::kSmallShape + 14.0f;
            DrawSmallCover(draw, game, ImVec2(p.x + 7.0f, p.y + 5.0f), ImVec2(p.x + 7.0f + coverHeight * Covers::kSmallShape, q.y - 5.0f), selected, missing);
            const char* kind = KindOfGame(game);
            const float right = q.x - 14.0f - ImGui::GetFont()->CalcTextSizeA(small_line, FLT_MAX, 0.0f, kind).x;
            draw->AddText(ImGui::GetFont(), small_line, ImVec2(right, p.y + (rowHeight - small_line) * 0.5f), detail, kind);
            TextUpTo(draw, ImVec2(left, top), right - 14.0f, title, game.title, line);
            std::string about = game.version.empty() ? game.name : game.version + "  -  " + game.name;
            if (missing)
                about += "  -  not on the SD card";
            TextUpTo(draw, ImVec2(left, top + line + 3.0f), right - 14.0f, detail, about, small_line);
        }
        row++;
    }
    ImGui::PopStyleColor(4);
    ImGui::PopStyleVar();
    ImGui::EndChild();

    ImGui::SameLine(0.0f, gap);
    BeginPanel("Cover", ImVec2(coverWidth, area.y), ImVec2(16.0f, 16.0f), ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    if (under) {
        const Covers::Picture* cover = Covers::Large(under->name);
        if (cover && !cover->texture && !under->parent.empty())
            cover = Covers::Large(under->parent);
        const float width = ImGui::GetContentRegionAvail().x;
        const std::vector<std::string> features = Features(*under);
        const float below = DrawFeatures(nullptr, ImVec2(0.0f, 0.0f), width, features, small_line);
        const float text = line * 1.15f * 2.0f + small_line * 2.0f + below + 36.0f;   // the title may take two lines
        const float height = ImGui::GetContentRegionAvail().y - text;
        const ImVec2 p = ImGui::GetCursorScreenPos();
        draw = ImGui::GetWindowDrawList();
        if (cover && cover->texture) {
            Themes::Tint(cover->tint[0], cover->tint[1], cover->tint[2]);
            float w = width, h = w * float(cover->height) / float(cover->width);
            if (h > height) { h = height; w = h * float(cover->width) / float(cover->height); }
            const ImVec2 a(p.x + (width - w) * 0.5f, p.y + (height - h) * 0.5f);
            draw->AddImageRounded((ImTextureID)(intptr_t)cover->texture, a, ImVec2(a.x + w, a.y + h), ImVec2(0, 0), ImVec2(1, 1), IM_COL32_WHITE, Themes::Rounding());
        }
        else {
            const ImVec2 q(p.x + width, p.y + height);
            draw->AddRectFilled(p, q, Themes::Get32(Themes::Colour::Text, 0.05f), Themes::Rounding());
        }
        if (cover && !cover->texture) {
            const std::string hint = "Covers/" + under->name + ".png";
            const float hintSize = small_line, y = p.y + height * 0.5f;
            const ImVec2 a = ImGui::CalcTextSize("No cover"), b = ImGui::GetFont()->CalcTextSizeA(hintSize, FLT_MAX, 0.0f, hint.c_str());
            draw->AddText(ImVec2(p.x + (width - a.x) * 0.5f, y - a.y - 2.0f), Themes::Get32(Themes::Colour::Dim), "No cover");
            draw->AddText(ImGui::GetFont(), hintSize, ImVec2(p.x + (width - b.x) * 0.5f, y + 4.0f), Themes::Get32(Themes::Colour::Dim, 0.8f), hint.c_str());
        }
        ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + height + 12.0f));
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.15f);
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 3.0f));
        ImGui::TextWrapped("%s", under->title.c_str());
        ImGui::PopFont();
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.8f);
        for (const std::string& about : { under->version, AboutGame(*under) + "  -  " + under->HardwareName() })
            if (!about.empty())
                ImGui::TextDisabled("%s", about.c_str());
        const ImVec2 at = ImGui::GetCursorScreenPos();
        DrawFeatures(draw, ImVec2(at.x, at.y + 6.0f), width, features, small_line);
        ImGui::PopStyleVar();
        ImGui::PopFont();
    }
    ImGui::EndChild();
}
#else
static void DrawGameList(const std::map<std::string, Game>& games, const std::set<std::string>& installed, int& selectedGameIndex, bool& exit, bool focus)
{
#ifdef __SWITCH__
    // List on the left, cover of the game under the cursor on the right.
    const float coverWidth = std::floor(ImGui::GetContentRegionAvail().x * 0.30f);
    const float listWidth = ImGui::GetContentRegionAvail().x - coverWidth - ImGui::GetStyle().ItemSpacing.x;
    ImGui::BeginChild("TableRegion", ImVec2(listWidth, 0.0f), true, ImGuiWindowFlags_HorizontalScrollbar);
    ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.85f);   // a bit smaller, so the columns fit
#else
    // Fill the rest of the window with the list.
    ImGui::BeginChild("TableRegion", ImVec2(0.0f, 0.0f), true, ImGuiWindowFlags_HorizontalScrollbar);
#endif

#ifdef __SWITCH__
    // The table scrolls by itself, with its header row frozen at the top, so
    // the column names stay visible while moving down the list.
    const ImGuiTableFlags tableFlags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_ScrollY;
    const ImVec2 tableSize(0.0f, ImGui::GetContentRegionAvail().y);
#else
    const ImGuiTableFlags tableFlags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit;
    const ImVec2 tableSize(0.0f, 0.0f);
#endif
    if (ImGui::BeginTable("Games", 3, tableFlags, tableSize))
    {
        ImGui::TableSetupColumn("TITLE");
        ImGui::TableSetupColumn("ROM NAME");
        ImGui::TableSetupColumn("VERSION");
#ifdef __SWITCH__
        ImGui::TableSetupScrollFreeze(0, 1);    // keep the header row on screen
#endif

#ifdef __SWITCH__
        // Plain header row: labels only, so the controller cursor can't land on them.
        ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
        for (int column = 0; column < ImGui::TableGetColumnCount(); column++) {
            ImGui::TableSetColumnIndex(column);
            ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg, ImGui::GetColorU32(ImGuiCol_TableHeaderBg));
            ImGui::TextUnformatted(ImGui::TableGetColumnName(column));
        }
#else
        ImGui::TableHeadersRow();
#endif

        int row = 0;
        for (const auto& g : games) {

            const bool missing = !installed.count(g.second.name);

            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            if (missing) {
                ImGui::TextDisabled("%s", g.second.title.c_str());
            }
            else {
                ImGui::Text("%s", g.second.title.c_str());
            }
            ImGui::TableSetColumnIndex(1);
            // Put the controller cursor on the selected game (or the first one).
            if (focus && (row == selectedGameIndex || (selectedGameIndex < 0 && row == 0))) {
                ImGui::SetKeyboardFocusHere();
            }
            if (ImGui::Selectable(g.second.name.c_str(), selectedGameIndex == row, ImGuiSelectableFlags_SpanAllColumns)) {
#ifdef __SWITCH__
                // Choosing a game (A) starts it straight away.
                exit = true;
#else
                // Pressing A on the game that is already selected starts it.
                if (selectedGameIndex == row) {
                    exit = true;
                }
#endif
                selectedGameIndex = row;
            }
#ifdef __SWITCH__
            if (ImGui::IsItemFocused() || ImGui::IsItemHovered() ||
                (s_coverGame.empty() && row == std::max(selectedGameIndex, 0))) {
                s_coverGame = g.second.name;
                s_coverParent = g.second.parent;
            }
#endif

            if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) {
                exit = true;
            }

            ImGui::TableSetColumnIndex(2);
            ImGui::Text("%s", g.second.version.c_str());

            row++;
        }

        ImGui::EndTable();
    }

#ifdef __SWITCH__
    ImGui::PopFont();
#endif
    ImGui::EndChild();

#ifdef __SWITCH__
    ImGui::SameLine();
    DrawCoverPanel(ImVec2(coverWidth, 0.0f));
#endif
}
#endif

static void GUI(const ImGuiIO& io, Util::Config::Node& config, const std::map<std::string, Game>& games, const std::set<std::string>& installed, bool& onlyInstalled, int& selectedGameIndex, bool& exit, bool& saveSettings, SDL_Window* window, std::shared_ptr<CInputs>& inputs, KeyBindState& kb)
{
    ImVec4 clear_color = ImVec4(0.0f, 0.5f, 192/255.f, 1.00f);

    // Two screens: the game list (with Load game / Load Defaults / Exit on top)
    // and the settings, toggled with + on the controller (F1 on a keyboard).
    static bool showSettings = false;
    static bool focusPending = true;

#ifdef __SWITCH2__
    static const char* const tabNames[] = { "General", "Video", "Audio", "Controller", "Buttons", "Themes", "Credits" };
    const int tabCount = int(sizeof(tabNames) / sizeof(tabNames[0]));
    static int currentTab = 0;
    const auto TabOpen = [](const char* name) { return showSettings && strcmp(name, tabNames[currentTab]) == 0; };
    Themes::Update(config);
    Covers::Update();
    // Which buttons are read, before SwitchPads is updated: in two of the tabs
    // those of a game, so that a split pair works there as in a game
    if (TabOpen("Controller"))
        GameButtons::Configure(config, PadLayout::Shooting);
    else if (TabOpen("Buttons"))
        GameButtons::Configure(config, ButtonsTab::ShownGroup());
    else
        SwitchPads::Configure(SwitchPads::Setup());
#endif

    // Start the Dear ImGui frame
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL2_NewFrame();
#ifdef __SWITCH2__
    MenuPads::Update(config, !TabOpen("Controller"), ButtonsTab::Choosing());
    const MenuPads::State& pads = MenuPads::Get();
#endif
    ImGui::NewFrame();

    ImGui::SetNextWindowSize(ImVec2(400, 400), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);

#ifdef __SWITCH2__
    if (pads.pointing)
        ImGui::SetNavCursorVisible(false);
    // B goes back. Not when it has just closed or left something.
    static bool busy = false;
    const bool back = !busy && (pads.back || ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false));
    Themes::DrawBackdrop();
    ImGui::Begin("Custom Window", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBringToFrontOnFocus);
    // Both screens have a bar at the top and one at the bottom
    ImGui::SetCursorPos(ImVec2(kSide, kTopBar + 16.0f));
    const ImVec2 inside(ImGui::GetIO().DisplaySize.x - kSide * 2.0f, ImGui::GetIO().DisplaySize.y - kTopBar - kBottomBar - 34.0f);
#else
    ImGui::Begin("Custom Window", nullptr, ImGuiWindowFlags_NoTitleBar); // Explicitly set a window name
#endif

    bool toggleSettings = false;
    const bool popupOpen = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);
    if (!popupOpen && !kb.waitingForInput &&
        (ImGui::IsKeyPressed(ImGuiKey_GamepadStart, false) || ImGui::IsKeyPressed(ImGuiKey_F1, false))) {
        toggleSettings = true;
    }
#ifdef __SWITCH2__
    if (!popupOpen && (pads.settings || (showSettings && back)))
        toggleSettings = true;
    // A pointer that chose nothing took the cursor out of the list: the stick
    // has to find it again
    if (!popupOpen && !pads.pointing && ImGui::GetCurrentContext()->NavWindow == ImGui::GetCurrentWindow())
        focusPending = true;
#endif

    if (!showSettings) {
#ifdef __SWITCH2__
        if (back)
            focusPending = true;        // or the cursor would leave the list
#endif

#ifndef __SWITCH__
        // draw button options
        DrawButtonOptions(config, selectedGameIndex, exit, saveSettings);

        // Right-aligned hint, also clickable for touch / mouse.
        const char* hint = "(+) Settings";
        ImGui::SameLine();
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize(hint).x);
        ImGui::TextDisabled("%s", hint);
        if (ImGui::IsItemClicked()) {
            toggleSettings = true;
        }

        ImGui::Spacing();
#endif
#ifdef __SWITCH__
        // Switch: logo header and the game list (+ opens the settings, HOME closes the program).
#ifdef __SWITCH2__
        const bool minusQuits = config["MinusQuits"].ValueAsDefault<bool>(true);
        if (minusQuits && !popupOpen && (ImGui::IsKeyPressed(ImGuiKey_GamepadBack, false) || pads.quit))
            s_quitProgram = true;
        // The button printed Y is ImGui's upper one
        if (!popupOpen && (ImGui::IsKeyPressed(ImGuiKey_GamepadFaceUp, false) || pads.update) && !UpdateScreen::Hint().empty())
            UpdateScreen::Open();
        if (!popupOpen && !installed.empty() && (s_checkRoms || ImGui::IsKeyPressed(ImGuiKey_GamepadR1, false) || pads.check || ImGui::IsKeyPressed(ImGuiKey_F2, false))) {
            std::vector<std::string> zips;
            for (const std::string& name : installed)
                zips.push_back("ROMs/" + name + ".zip");
            RomScreen::Open(config["GameXMLFile"].ValueAs<std::string>(), zips);
        }
        s_checkRoms = false;
#else
        const bool minusQuits = false;
#endif
#ifdef __SWITCH2__
        const std::string update = UpdateScreen::Hint();
        DrawTopBar(update.empty() ? (std::to_string(games.size()) + (games.size() == 1 ? " game" : " games")).c_str() : update.c_str(), !update.empty());
        // With a single Joy-Con the ones it does not have are for the pointer
        const bool leftOne = pads.hold == PadLayout::LeftAlone, single = pads.single;
        std::vector<Hint> hints = { { leftOne ? "Right" : "A", "Play" }, { leftOne ? "-" : "+", "Settings" }, { leftOne ? "" : "R", "Check games" } };
        if (!update.empty())
            hints.push_back({ leftOne ? "" : "Y", "Update" });
        if (minusQuits)
            hints.push_back({ single ? "" : "-", "Quit" });
        if (single)
            hints.push_back({ "Stick", "Press to center" });
        const int tapped = DrawBottomBar(hints);
        const std::string what = tapped < 0 ? "" : hints[tapped].text;
        toggleSettings |= what == "Settings";
        s_checkRoms |= what == "Check games";
        s_quitProgram |= what == "Quit";
        if (what == "Update")
            UpdateScreen::Open();
        ImGui::BeginChild("Games", ImVec2(inside.x + kShadow, inside.y + kShadow), 0, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoNav);
#else
        DrawHeader(toggleSettings, minusQuits);
#endif
#endif

        DrawGameList(games, installed, selectedGameIndex, exit, focusPending);
#ifdef __SWITCH2__
        ImGui::EndChild();
#endif
        focusPending = false;

        // Don't leave the menu for a game whose ROMs aren't there: say so instead.
        static std::string missingZip;
        if (exit && selectedGameIndex >= 0) {
            missingZip = MissingRomZip(GetGame(games, selectedGameIndex), installed);
            if (!missingZip.empty()) {
                exit = false;
                ImGui::OpenPopup("ROM not found");
            }
        }

        if (ImGui::BeginPopupModal("ROM not found", NULL, ImGuiWindowFlags_AlwaysAutoResize)) {

            ImGui::Text("This game is not on the SD card.");
            ImGui::Text("Missing file: ROMs/%s", missingZip.c_str());
            ImGui::Separator();

            bool close = ImGui::Button("OK", ImVec2(120, 0));
#ifdef __SWITCH2__
            close |= BackPressed();
#endif
            if (close) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::SetItemDefaultFocus();

            ImGui::EndPopup();
        }

    }
    else {

#ifdef __SWITCH2__
        // L and R go from tab to tab, unless something else is waiting for a
        // button or a value is being changed
        int tab = DrawTabs(tabNames, tabCount, currentTab);
        if (tab < 0 && !popupOpen && !ButtonsTab::Choosing() && !ImGui::IsAnyItemActive()) {
            const int step = (ImGui::IsKeyPressed(ImGuiKey_GamepadR1) || ImGui::IsKeyPressed(ImGuiKey_F4) ? 1 : 0) -
                             (ImGui::IsKeyPressed(ImGuiKey_GamepadL1) || ImGui::IsKeyPressed(ImGuiKey_F3) ? 1 : 0);
            if (step + pads.tab)
                tab = (currentTab + tabCount + step + pads.tab) % tabCount;
        }
        if (tab >= 0 && tab != currentTab) {
            currentTab = tab;
            focusPending = true;
        }
        const bool leftOne = pads.hold == PadLayout::LeftAlone;
        std::vector<Hint> hints = { { leftOne ? "Right" : "A", "Choose" }, { leftOne ? "Down" : "B", "Back to the games" },
                                    { !pads.single ? "L/R" : leftOne ? "L" : "R", "Other tab" } };
        if (TabOpen("Controller") || pads.single)
            hints.push_back({ "Stick", "Press to center" });
        if (DrawBottomBar(hints) == 1)
            toggleSettings = true;
        // A window of its own for each tab, which keeps its place
        BeginPanel(tabNames[currentTab], inside, ImVec2(22.0f, 16.0f));
        if (focusPending) {
            ImGui::SetScrollY(0.0f);
            ImGui::SetKeyboardFocusHere();
            focusPending = false;
        }
        bool controllerTabOpen = false;
        auto BeginTab = [&](const char* name) { return strcmp(name, tabNames[currentTab]) == 0; };
        auto EndTab = []() {};
        auto FullWidthTab = []() {};
#else
        auto BeginTab = [](const char* name) { return ImGui::BeginTabItem(name); };
        auto EndTab = []() { ImGui::EndTabItem(); };
        if (focusPending) {
            ImGui::SetKeyboardFocusHere();
            focusPending = false;
        }
        if (ImGui::Button("Back")) {
            toggleSettings = true;
        }
        ImGui::SameLine();
        ImGui::TextDisabled("(+) Back to game list");

        ImGui::Spacing();

        // draw the tabbed options
#ifdef __SWITCH__
        // The tabs (General, Core, Video, Audio, Credits) share the full width.
        const int tabCount = 5;
        const float tabWidth = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemInnerSpacing.x * (tabCount - 1)) / tabCount;
        auto FullWidthTab = [tabWidth]() { ImGui::SetNextItemWidth(tabWidth); };
#else
        auto FullWidthTab = []() {};
#endif
#endif
#ifdef __SWITCH2__
        {
#else
        if (ImGui::BeginTabBar("MyTabBar", ImGuiTabBarFlags_FittingPolicyResizeDown)) {
#endif
#ifdef __SWITCH2__
            if (BeginTab("General"))
                DrawGeneralTab(config, installed, onlyInstalled, selectedGameIndex);
            if (BeginTab("Video"))
                DrawVideoTab(config);
            if (BeginTab("Audio"))
                DrawAudioTab(config);
#else
            FullWidthTab();
            if (BeginTab("General")) {
                UpdateTempValues(config, "General", true);
                CreateControls(config, "General");      // ShowFPSOnScreen
                UpdateTempValues(config, "General", false);
                if (ImGui::Checkbox("Only show games found in ROMs folder", &onlyInstalled)) {
                    selectedGameIndex = -1;     // row numbers refer to the other list now
                }
                ImGui::SameLine();
                ImGui::TextDisabled("(%d found)", (int)installed.size());

                ImGui::Spacing();
                if (ImGui::Button("Load Defaults")) {
                    ImGui::OpenPopup("Confirm Load Defaults");
                }
                if (ImGui::BeginPopupModal("Confirm Load Defaults", NULL, ImGuiWindowFlags_AlwaysAutoResize)) {
                    ImGui::Text("Restore the default settings (video, audio, core and controls)?");
                    ImGui::Separator();
                    if (ImGui::Button("Yes", ImVec2(120, 0))) {
                        LoadDefaultSettings(config);
                        ImGui::CloseCurrentPopup();
                    }
                    ImGui::SameLine();
                    if (ImGui::Button("Cancel", ImVec2(120, 0))) {
                        ImGui::CloseCurrentPopup();
                    }
                    ImGui::SetItemDefaultFocus();
                    ImGui::EndPopup();
                }
                EndTab();
                inputs = nullptr;
            }
            FullWidthTab();
            if (BeginTab("Core")) {
#ifdef __SWITCH__
                DrawPowerPCFrequency(config);       // before UpdateTempValues(), like the resolution
#endif
                UpdateTempValues(config, "Core", true);
                CreateControls(config, "Core");
                UpdateTempValues(config, "Core", false);
                EndTab();
                inputs = nullptr;
            }
            FullWidthTab();
            if (BeginTab("Video")) {
                // Before UpdateTempValues(): a preset change must not be
                // overwritten by the tab's values from before the change.
                DrawResolutionPreset(config);
                UpdateTempValues(config, "Video", true);
                CreateControls(config, "Video");
                UpdateTempValues(config, "Video", false);
                EndTab();
                inputs = nullptr;
            }
            FullWidthTab();
            if (BeginTab("Audio")) {
                UpdateTempValues(config, "Sound", true);
                CreateControls(config, "Sound");
                UpdateTempValues(config, "Sound", false);
                EndTab();
                inputs = nullptr;
            }
#endif
#ifdef __SWITCH2__
            FullWidthTab();
            if (BeginTab("Controller")) {
                controllerTabOpen = true;
                DrawControllerTab(config);
                EndTab();
                inputs = nullptr;
            }
            if (!controllerTabOpen)
                StopAimTest();
            FullWidthTab();
            if (BeginTab("Buttons")) {
                DrawButtonsTab(config);
                EndTab();
                inputs = nullptr;
            }
#endif
#ifdef __SWITCH__
            FullWidthTab();
#ifdef __SWITCH2__
            if (BeginTab("Themes")) {
                Themes::DrawTab(config);
                EndTab();
                inputs = nullptr;
            }
#endif
            if (BeginTab("Credits")) {
                DrawCredits();
                EndTab();
                inputs = nullptr;
            }
#endif
#ifndef __SWITCH__
            // Switch: only Core, Video and Audio are shown.
            if (BeginTab("Networking")) {
                UpdateTempValues(config, "Network", true);
                CreateControls(config, "Network");
                UpdateTempValues(config, "Network", false);
                EndTab();
                inputs = nullptr;
            }
            if (BeginTab("Misc")) {
                UpdateTempValues(config, "Misc", true);
                CreateControls(config, "Misc");
                UpdateTempValues(config, "Misc", false);
                EndTab();
                inputs = nullptr;
            }
            if (BeginTab("ForceFeedback")) {
                UpdateTempValues(config, "ForceFeedback", true);
                CreateControls(config, "ForceFeedback");
                UpdateTempValues(config, "ForceFeedback", false);
                EndTab();
                inputs = nullptr;
            }
            if (BeginTab("Sensitivity")) {
                UpdateTempValues(config, "Sensitivity", true);
                CreateControls(config, "Sensitivity");
                UpdateTempValues(config, "Sensitivity", false);
                if (ImGui::Button("Joystick calibration")) {
                    if (inputs == nullptr) {
                        if (inputs == nullptr) {
                            inputs = GetInputSystem(config, window);
                        }
                    }
                    inputs->CalibrateJoysticks();
                    inputs->StoreToConfig(&config);
                }
                EndTab();
                inputs = nullptr;
            }
            if (BeginTab("Key bindings")) {

                if (inputs == nullptr) {
                    inputs = GetInputSystem(config, window);
                }

                auto inputList = inputs->GetGameInputs(GetGame(games,selectedGameIndex));

                if (ImGui::BeginTable("KeyTable", 3, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg)) {

                    ImGui::TableSetupColumn("Group");
                    ImGui::TableSetupColumn("Action");
                    ImGui::TableSetupColumn("Keys");
                    ImGui::TableHeadersRow();

                    AddKeys(config, kb, inputList);

                    ImGui::EndTable();
                }
                
                EndTab();
            }

#endif

#ifndef __SWITCH2__
            ImGui::EndTabBar();
#endif
        }
#ifdef __SWITCH2__
        ImGui::EndChild();
#endif

    }

    if (toggleSettings) {
        showSettings = !showSettings;
        focusPending = true;
        inputs = nullptr;
        kb.Reset();
    }

#ifdef __SWITCH2__
    Notice::Draw();
    RomScreen::Draw();
    if (UpdateScreen::Draw(config, !showSettings))
        s_restart = s_quitProgram = true;
    MenuPads::DrawPointers();
    busy = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId) || ImGui::IsAnyItemActive() || ButtonsTab::Choosing();
#endif

    ImGui::End(); // Close the window


    // Rendering
    ImGui::Render();
    
    glViewport(0, 0, (int)io.DisplaySize.x, (int)io.DisplaySize.y);
    glClearColor(clear_color.x * clear_color.w, clear_color.y * clear_color.w, clear_color.z * clear_color.w, clear_color.w);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

static std::string GetRomPath(int selectedGame, const std::map<std::string, Game>& games)
{
    if (selectedGame >= 0) {
        int index = 0;
        for (auto& g : games) {
            if (selectedGame == index) {
                return (std::filesystem::path("ROMs") / (g.second.name + ".zip")).string();        // todo config rom directory? File dialog will be a bit more tricky cross platform but we can specifiy edit box for manual path entry        
            }
            index++;
        }
    }

    return {};  // no game
}

static float GetDPIScale(SDL_Window* window)
{
    int displayIndex = SDL_GetWindowDisplayIndex(window);
    float ddpi = 96.0f; // Default fallback
    if (SDL_GetDisplayDPI(displayIndex, &ddpi, nullptr, nullptr) != 0) {
        SDL_Log("Failed to get DPI: %s", SDL_GetError());
    }

    return ddpi / 96.0f;
}

// The menu edits and saves the [ Global ] section only. Keep the game
// sections the player added by hand (e.g. "[ lostwsga ]"), with their
// comments, by copying their text from the file being replaced.
static std::string ReadGameSections(const std::string& path)
{
    std::ifstream in(path);
    std::string line, out;
    bool keep = false;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        size_t start = line.find_first_not_of(" \t");
        if (start != std::string::npos && line[start] == '[') {
            size_t end = line.find(']', start);
            std::string name = end == std::string::npos ? "" : line.substr(start + 1, end - start - 1);
            name.erase(0, name.find_first_not_of(" \t"));
            name.erase(name.find_last_not_of(" \t") + 1);
            keep = !name.empty() && name != "Global";
        }
        if (keep)
            out += line + "\n";
    }
    return out;
}

std::vector<std::string> RunGUI(const std::string& configPath, Util::Config::Node& config)
{
    // Initialize SDL
#ifdef __SWITCH__
    // The Joy-Cons / Pro Controller drive the menu (ImGui gamepad navigation).
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) < 0) {
#else
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
#endif
        std::cerr << "SDL could not initialize! Error: " << SDL_GetError() << std::endl;
        return {};
    }

    // Set OpenGL attributes
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);

    // Create window with graphics context
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
#ifdef __SWITCH__
    // Must match CreateGLScreen() in Main.cpp exactly: the emulator takes this
    // window and context over, and SDL rebuilds the EGL surface from the
    // current attributes, which must give the context's EGL config.
    SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
#endif
#ifdef __SWITCH__
    // Same flags as the emulator's own window, which takes this one over. A
    // resizable window would also be resized by SDL on every dock/undock.
    SDL_WindowFlags window_flags = (SDL_WindowFlags)(SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN | SDL_WINDOW_INPUT_FOCUS);
#else
    SDL_WindowFlags window_flags = (SDL_WindowFlags)(SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI | SDL_WINDOW_INPUT_FOCUS);
#endif

    // Create SDL window
#ifdef __SWITCH2__
    // Or go on with the one of the game that was played
    void* oldContext = nullptr;
    SDL_Window* window = StartAnew::TakeWindow(&oldContext);
    if (!window)
        window = SDL_CreateWindow("SuperSetup", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1280, 720, window_flags);
#elif defined(__SWITCH__)
    SDL_Window* window = SDL_CreateWindow("SuperSetup", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1280, 720, window_flags);
#else
    SDL_Window* window = SDL_CreateWindow("SuperSetup", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 950, 600, window_flags);
#endif
    if (!window) {
        std::cerr << "Window could not be created! Error: " << SDL_GetError() << std::endl;
        SDL_Quit();
        return {};
    }

    // Create OpenGL context
#ifdef __SWITCH2__
    SDL_GLContext glContext = oldContext ? static_cast<SDL_GLContext>(oldContext) : SDL_GL_CreateContext(window);
#else
    SDL_GLContext glContext = SDL_GL_CreateContext(window);
#endif
    if (!glContext) {
        std::cerr << "OpenGL context could not be created! Error: " << SDL_GetError() << std::endl;
        SDL_DestroyWindow(window);
        SDL_Quit();
        return {};
    }

    SDL_GL_MakeCurrent(window, glContext);
    SDL_GL_SetSwapInterval(1); // Enable vsync

#ifdef __SWITCH__
    // No system libGL: load the GL functions for this context (glad).
    if (glewInit() != GLEW_OK) {
        std::cerr << "Unable to load OpenGL functions" << std::endl;
        SDL_GL_DeleteContext(glContext);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return {};
    }
    SwitchAddGamepadMappings();
#endif

    // Setup ImGui context
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;     // Enable Keyboard Controls
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;      // Enable Gamepad Controls

#ifdef __SWITCH2__
    Themes::AddFont();
#else
    io.Fonts->AddFontDefaultVector();
#endif

    ImGui::GetIO().IniFilename = nullptr;                      // we don't need to save window positions between runs

    // Setup Dear ImGui style
    ImGui::StyleColorsDark();
    //ImGui::StyleColorsLight();
    //ImGui::StyleColorsClassic();

    ImGuiStyle& style = ImGui::GetStyle();
    float scale = GetDPIScale(window);
    //style.ScaleAllSizes(scale);
#ifdef __SWITCH__
    // Readable on a TV and on the handheld screen.
    style.FontScaleMain = 1.5f;
    style.ScaleAllSizes(1.5f);
    (void)scale;
#ifdef __SWITCH2__
    style.FramePadding = ImVec2(10.0f, 6.0f);
    style.ItemSpacing = ImVec2(12.0f, 8.0f);
    Themes::Update(config, 1.0f, true);
#endif
#endif

    // Setup Platform/Renderer backends
    ImGui_ImplSDL2_InitForOpenGL(window, glContext);
    ImGui_ImplOpenGL3_Init("#version 410");

    std::string xmlFile = config["GameXMLFile"].ValueAs<std::string>();
    GameLoader loader(xmlFile);
    const auto& allGames = loader.GetGames();

    // ROM sets present in the ROMs folder (the path GetRomPath() builds).
    // Checked once here: the SD card is slow to query every frame.
    std::set<std::string> installed;
    std::map<std::string, Game> installedGames;
    for (const auto& g : allGames) {
        if (RomZipExists(g.second.name)) {
            installed.insert(g.second.name);
            installedGames.insert(g);
        }
    }
#ifdef __SWITCH2__
    s_allGames = &allGames;
    RenameCovers(config, installed);
#endif
    bool onlyInstalled = !installedGames.empty();
    auto currentList = [&]() -> const std::map<std::string, Game>& {
        return onlyInstalled ? installedGames : allGames;
    };
    int selectedGame = -1;  // -1 means no selection
    std::vector<std::string> romFiles;
    std::string path;

#ifdef __SWITCH2__
    Notice::Take();
    UpdateScreen::Start(config);
    // The cursor starts on the game that was played last
    const std::string last = config["LastGame"].ValueAsDefault<std::string>("");
    if (installed.count(last))
        s_coverGame = last;
#endif

    // Main loop
    std::shared_ptr<CInputs> inputs;
    bool saveSettings = true;
    bool running = true;
    KeyBindState kb{};
    bool exit = false;
    SDL_Event event{};

    while (running) {

        while (SDL_PollEvent(&event)) {

            ImGui_ImplSDL2_ProcessEvent(&event);

            if (event.type == SDL_QUIT) {
                goto exitNoSave;
            }
        }

        GUI(io, config, currentList(), installed, onlyInstalled, selectedGame, exit, saveSettings, window, inputs, kb);

        std::this_thread::sleep_for(std::chrono::milliseconds(5));

        SDL_GL_SwapWindow(window);

        if (exit) {
            break;
        }
#ifdef __SWITCH2__
        if (s_quitProgram) {
            selectedGame = -1;      // no game: settings are saved and the program ends
            break;
        }
#endif
    }

    {
    path = GetRomPath(selectedGame, currentList());
#ifdef __SWITCH2__
    if (!path.empty()) {
        // The controls of the game, from now until it runs
        const Game chosen = GetGame(currentList(), selectedGame);
        config.Set("LastGame", chosen.name);
        Util::Config::Node shown = config;
        GamePresets::Apply(shown, chosen, false);
        ControlsScreen::Open(window, shown, chosen);
        RunState::Step(RunState::Stage::Chosen, "leaving the game list for " + path);
    }
    StopAimTest();
    MenuPads::Stop();
    RomScreen::Stop();
    Updater::Cancel();      // no network during a game
#endif
    if (!path.empty()) {
        romFiles.emplace_back(path);
    }
    
    auto Save = [&]() {
        const std::string gameSections = ReadGameSections(configPath);
        Util::Config::WriteINIFile(configPath, config, "");
        if (!gameSections.empty()) {
            std::ofstream out(configPath, std::ios::app);
            out << gameSections;
        }
    };
    if (saveSettings) {
#ifdef __SWITCH2__
        ControlsScreen::During(Save);
#else
        Save();
#endif
    }
    }

exitNoSave:

    // Cleanup resources
#ifdef __SWITCH2__
    StopAimTest();
    MenuPads::Stop();
    RomScreen::Stop();
    Updater::Cancel();
#endif
#ifdef __SWITCH__
    FreeLogo();
#ifdef __SWITCH2__
    Covers::Stop();
#else
    FreeCovers();
#endif
#endif
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();
#ifdef __SWITCH2__
    Themes::CloseFont();
#endif

#ifdef __SWITCH__
    if (!romFiles.empty()) {
        // Keep the window and context for the emulator (see Gui.h).
        s_guiWindow = window;
        s_guiContext = glContext;
        return romFiles;
    }
#endif
    SDL_GL_DeleteContext(glContext);
    SDL_DestroyWindow(window);
    SDL_Quit();

    return romFiles;
}

#ifdef __SWITCH2__
bool GuiWantsRestart()
{
    return s_restart;
}
#endif

#ifdef __SWITCH__
SDL_Window *TakeGuiWindow(void **glContext)
{
    SDL_Window *window = s_guiWindow;
    *glContext = s_guiContext;
    s_guiWindow = nullptr;
    s_guiContext = nullptr;
    return window;
}
#endif


