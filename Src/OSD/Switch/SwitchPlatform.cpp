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
 * SwitchPlatform.cpp
 *
 * Nintendo Switch (libnx) support for the SDL front end. Deliberately does
 * not include Supermodel headers (see SwitchPlatform.h).
 */

#include "SwitchPlatform.h"

#include <switch.h>
#include <SDL2/SDL.h>
#ifdef __SWITCH2__
#include "LogFiles.h"
#include "Handover.h"
#include "StartAnew.h"
#include "RunState.h"
#endif

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

static bool s_nxlink = false;

static bool FileExists(const std::string &path)
{
  struct stat st;
  return stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

static void MakeDir(const std::string &path)
{
  mkdir(path.c_str(), 0777);   // fails harmlessly if it already exists
}

static bool CopyFile(const std::string &from, const std::string &to)
{
  FILE *in = fopen(from.c_str(), "rb");
  if (!in)
    return false;
  FILE *out = fopen(to.c_str(), "wb");
  if (!out)
  {
    fclose(in);
    return false;
  }
  char buf[64 * 1024];
  size_t n;
  bool ok = true;
  while ((n = fread(buf, 1, sizeof(buf), in)) > 0)
  {
    if (fwrite(buf, 1, n, out) != n)
    {
      ok = false;
      break;
    }
  }
  fclose(in);
  fclose(out);
  return ok;
}

static std::string s_programPath = SWITCH_SUPERMODEL_ROOT "/" SWITCH_NRO_NAME;

const std::string &SwitchProgramPath()
{
  return s_programPath;
}

#ifdef __SWITCH2__
static bool ReadFile(const std::string &path, std::string &data)
{
  FILE *f = fopen(path.c_str(), "rb");
  if (!f)
    return false;
  char buf[16 * 1024];
  size_t n;
  data.clear();
  while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
    data.append(buf, n);
  fclose(f);
  return true;
}

// The game lists are bundled with the program and copied to the SD card, where
// they can be edited. After an update, a copy that was not edited is replaced
// by the new one. Config/bundled.txt says which version installed the copies
// and what they were: a checksum per file, 0 for a file that is the player's.
static void UpdateBundledFiles(const std::string &root)
{
  const std::string record = root + "/Config/bundled.txt";
  std::string text;
  ReadFile(record, text);
  if (text.compare(0, text.find('\n'), SWITCH_APP_VERSION) == 0)
    return;                               // done by an earlier start of this version

  std::string updated = SWITCH_APP_VERSION "\n";
  for (const char *file : { "Games.xml", "Music.xml" })
  {
    const std::string dest = root + "/Config/" + file;
    std::string bundled, installed;
    if (!ReadFile(std::string("romfs:/Config/") + file, bundled) || !ReadFile(dest, installed))
      continue;
    const std::string key = std::string("\n") + file + " ";
    const size_t at = text.find(key);
    const unsigned long known = at == std::string::npos ? 0 : strtoul(text.c_str() + at + key.size(), nullptr, 16);
    unsigned long crc = crc32Calculate(installed.data(), installed.size());
    const unsigned long bundledCrc = crc32Calculate(bundled.data(), bundled.size());
    if (crc != bundledCrc && known && crc == known)
    {
      if (CopyFile(std::string("romfs:/Config/") + file, dest))
        crc = bundledCrc;
      fprintf(stderr, "%s: replaced by the one of this version\n", file);
    }
    // A list the player changed stays. One from before the Model 2 games would
    // hide them all, though: it is kept under another name.
    else if (crc != bundledCrc && std::strcmp(file, "Games.xml") == 0 && installed.find("Sega Model 2") == std::string::npos)
    {
      const std::string old = root + "/Config/Games-before-1.1.xml";
      remove(old.c_str());
      if (rename(dest.c_str(), old.c_str()) == 0 && CopyFile(std::string("romfs:/Config/") + file, dest))
        crc = bundledCrc;
      fprintf(stderr, "Games.xml: had no Model 2 games. The old one is now Games-before-1.1.xml\n");
    }
    char line[64];
    snprintf(line, sizeof(line), "%s %08lX\n", file, crc == bundledCrc ? crc : 0ul);
    updated += line;
  }
  if (FILE *f = fopen(record.c_str(), "wb"))
  {
    fwrite(updated.data(), 1, updated.size(), f);
    fclose(f);
  }
}
#endif

void SwitchPlatformInit(const char *argv0)
{
  // argv[0] is the .nro's own path when started from the Homebrew Menu.
  if (argv0 && std::strncmp(argv0, "sdmc:/", 6) == 0 && FileExists(argv0))
    s_programPath = argv0;
#ifdef __SWITCH2__
  // Left by the updater: this version started, so the one before can go
  remove((s_programPath + ".old").c_str());
  remove((s_programPath + ".new").c_str());
#endif
#ifdef SWITCH_NXLINK
  // Debug builds (make NXLINK=1): send stdout/stderr to `nxlink -s` on the PC.
  if (R_SUCCEEDED(socketInitializeDefault()))
    s_nxlink = nxlinkStdio() >= 0;
#endif
#ifdef __SWITCH2__
  // The loader's console is gone once the window opens. Keep what is printed
  // before the log file exists (e.g. why OpenGL did not start) and what the
  // graphics driver writes to stderr.
  const bool logOutput = !s_nxlink;
#endif

  const std::string root = SWITCH_SUPERMODEL_ROOT;
  MakeDir("sdmc:/switch");
  MakeDir(root);
  for (const char *sub : { "Config", "ROMs", "NVRAM", "Saves", "Log", "Screenshots", "Assets", "Covers" })
    MakeDir(root + "/" + sub);

#ifdef __SWITCH2__
  MakeDir(root + "/Bezels");              // artwork beside the game
  MakeDir(root + "/NVRAM/GameShare");     // settings of the second cabinet
  chdir(root.c_str());
  RunState::Begin();                      // before this run adds to the logs
  if (logOutput)
  {
    // Both into one file. The system does not open a file twice for writing, so
    // stdout becomes the same file as stderr.
    if (freopen((root + "/" + LogFiles::kSystem).c_str(), "a", stderr))
    {
      setvbuf(stderr, nullptr, _IOLBF, 0);
      fflush(stdout);
      dup2(fileno(stderr), STDOUT_FILENO);
      setvbuf(stdout, nullptr, _IOLBF, 0);
    }
    fprintf(stderr, "%s", LogFiles::Heading(StartAnew::Times() ? "back at the game list" : "started").c_str());
  }
  Handover::Begin();
#endif

  // The front end uses relative paths (ROMs/<game>.zip in the GUI, the
  // GameXMLFile setting), so run from the root folder.
  chdir(root.c_str());

  // First launch: install the bundled configuration. Existing files are never
  // overwritten, so the player's own settings and input mappings survive
  // updates of the .nro.
  if (R_SUCCEEDED(romfsInit()))
  {
    for (const char *file : { "Supermodel.ini", "Games.xml", "Music.xml" })
    {
      std::string dest = root + "/Config/" + file;
      if (!FileExists(dest))
        CopyFile(std::string("romfs:/Config/") + file, dest);
    }
    for (const char *file : { "p1crosshair.bmp", "p2crosshair.bmp" })
    {
      std::string dest = root + "/Assets/" + file;
      if (!FileExists(dest))
        CopyFile(std::string("romfs:/Assets/") + file, dest);
    }
#ifdef __SWITCH2__
    UpdateBundledFiles(root);
#endif
    romfsExit();
  }
  // No CPU boost here: libnx's boost mode drops the GPU clock to 76.8 MHz.
  // Use an overclocking sysmodule (e.g. sys-clk) for more CPU speed, or
  // DockedBoost.cpp on Switch 2.
}

void SwitchPlatformShutdown()
{
#ifdef SWITCH_NXLINK
  if (s_nxlink)
    socketExit();
#endif
#ifdef __SWITCH2__
  RunState::End(Handover::Returning() || StartAnew::Asked());
#endif
  (void)s_nxlink;
}

void SwitchAddGamepadMappings()
{
  // SDL's Switch joystick driver reports buttons in this order:
  //   0 A, 1 B, 2 X, 3 Y, 4 L-stick, 5 R-stick, 6 L, 7 R, 8 ZL, 9 ZR,
  //   10 Plus, 11 Minus, 12 D-left, 13 D-up, 14 D-right, 15 D-down
  // and axes 0/1 left stick, 2/3 right stick. SDL ships a mapping for this
  // device with Xbox-style positions (the bottom button, B, acts as "A").
  // Replace it with the Nintendo layout: the button printed "A" acts as "A"
  // (confirm in the GUI, JOY1_BUTTON1 in Supermodel.ini), and so on.
  static const char *k_layout =
    "a:b0,b:b1,x:b2,y:b3,"
    "leftstick:b4,rightstick:b5,leftshoulder:b6,rightshoulder:b7,"
    "lefttrigger:b8,righttrigger:b9,start:b10,back:b11,"
    "dpleft:b12,dpup:b13,dpright:b14,dpdown:b15,"
    "leftx:a0,lefty:a1,rightx:a2,righty:a3";

  for (int i = 0; i < SDL_NumJoysticks(); i++)
  {
    char guid[64];
    SDL_JoystickGetGUIDString(SDL_JoystickGetDeviceGUID(i), guid, sizeof(guid));
    std::string mapping = std::string(guid) + ",Switch Controller," + k_layout;
    SDL_GameControllerAddMapping(mapping.c_str());   // replaces SDL's own entry
  }
}

void SwitchPinCurrentThread(int core)
{
#ifdef __SWITCH2__
  // A program has cores 0-5. Ask rather than assume: a thread that cannot be
  // pinned keeps every core, which is where libounce starts it.
  static const u64 s_cores = [] {
    u64 mask = 0;
    return R_SUCCEEDED(svcGetInfo(&mask, InfoType_CoreMask, CUR_PROCESS_HANDLE, 0)) ? mask : u64(0x7);
  }();
  if (core < 0 || core > 31 || !(s_cores & (u64(1) << core)))
    return;
#else
  if (core < 0 || core > 2)
    return;
#endif
  svcSetThreadCoreMask(CUR_THREAD_HANDLE, core, 1u << core);
}

#ifdef __SWITCH2__
void SwitchDrawingThread(int core)
{
  SwitchPinCurrentThread(core);
  svcSetThreadPriority(CUR_THREAD_HANDLE, 0x2C);
}
#endif

void SwitchSetupAudioThread()
{
  // Core 2 is shared only by the sound and drive boards (by nothing else on
  // Switch 2, where they have cores of their own). 0x2B: just above the
  // main thread (0x2C); the audio thread spends nearly all its time blocked in
  // audrenWaitFrame(), so it cannot starve anything.
  SwitchPinCurrentThread(2);
  svcSetThreadPriority(CUR_THREAD_HANDLE, 0x2B);
}

int SwitchCoreForThread(const char *name)
{
  // The main thread (core 0) runs the front end and OpenGL rendering.
  // The PowerPC main board gets a core of its own; sound and drive boards
  // share the last one.
  if (name && strcmp(name, "MainBoard") == 0)
    return 1;
#ifdef __SWITCH2__
  // Six cores: the audio thread keeps core 2, and each board gets its own.
  // Core 5 is left to the graphics driver's threads, which are not pinned.
  if (name && (strcmp(name, "DriveBoard") == 0 || strcmp(name, "Picture") == 0))    // (Model 3, Model 2)
    return 4;
  return 3;
#else
  return 2;
#endif
}

bool SwitchRelaunchToMenu()
{
    if (!envHasNextLoad())
        return false;

    const std::string &path = SwitchProgramPath();
    if (!FileExists(path))
        return false;

    // The loader's argv string starts with the program path, quoted.
    std::string args = "\"" + path + "\"";
    return R_SUCCEEDED(envSetNextLoad(path.c_str(), args.c_str()));
}

bool SwitchExitComboPressed()
{
    // Only reads the pad: padConfigureInput() stays as SDL set it up, so the
    // number of players SDL supports is not changed.
    static PadState pad;
    static bool initialized = false;
    static bool wasHeld = true;     // ignore a combo already held at start
    if (!initialized)
    {
        padInitializeDefault(&pad);
        initialized = true;
    }
    padUpdate(&pad);
    const u64 held = padGetButtons(&pad);
    const bool both = (held & HidNpadButton_Plus) && (held & HidNpadButton_Minus);
    const bool pressed = both && !wasHeld;
    wasHeld = both;
    return pressed;
}

bool SwitchCopyBundledConfig(const char *dest)
{
    if (R_FAILED(romfsInit()))
        return false;
    const bool ok = CopyFile("romfs:/Config/Supermodel.ini", dest);
    romfsExit();
    return ok;
}

bool SwitchReadRomfsFile(const char *path, std::vector<unsigned char> &data)
{
    if (R_FAILED(romfsInit()))
        return false;
    bool ok = false;
    if (FILE *f = fopen(path, "rb"))
    {
        fseek(f, 0, SEEK_END);
        const long size = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (size > 0)
        {
            data.resize(size_t(size));
            ok = fread(data.data(), 1, data.size(), f) == data.size();
        }
        fclose(f);
    }
    romfsExit();
    return ok;
}
