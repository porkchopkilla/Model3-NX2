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
 * GuestConsole.cpp
 *
 * Model3NX2 (December 2026). See GuestConsole.h.
 */

#ifdef __SWITCH2__

#include "GuestConsole.h"

#include <switch.h>
#if __has_include(<switch2/runtime/gameshare.h>)
#define HAVE_GAMESHARE
#include <switch2/runtime/gameshare.h>
#include "GuestScreen.h"
#include "PadLayout.h"
#include "SoundPace.h"
#include <atomic>
#include <algorithm>
#include <condition_variable>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>
#ifdef __aarch64__
#include <arm_neon.h>
#endif
#endif

void SwitchPinCurrentThread(int core);          // SwitchPlatform.cpp

namespace GuestConsole
{
#ifdef HAVE_GAMESHARE
  namespace
  {
    Callbacks s_callbacks = {};
    GameShareHost s_host = {};
    bool s_hostMade = false, s_windowOpen = false;
    NWindow s_window = {};
    std::unique_ptr<GuestScreen> s_screen;

    std::atomic<bool> s_stop{ false }, s_connected{ false }, s_dim{ false };
    std::thread s_service, s_presenter;
    std::mutex s_nameMutex;
    std::string s_name;

    constexpr Result kNotNow = MAKERESULT(203, 23);     // 2203-0023

    // The newest picture. One buffer is written, one shown, one lies ready.
    std::mutex s_pictureMutex;
    std::condition_variable s_pictureCame;
    std::vector<uint8_t> s_buffers[3];
    struct Columns { unsigned x, width; bool flipped; } s_columns[3];     // of the buffers
    int s_writing = 0, s_ready = 1, s_showing = 2;
    bool s_fresh = false;
    std::mutex s_writeMutex;
    std::shared_ptr<const std::vector<uint8_t>> s_around;
    u32 s_aroundNumber = 0;

    // The processor keeps no copy of the graphics chip's memory at hand, so what
    // counts is to ask for much at once
    void CopyOut(uint8_t *to, const uint8_t *from, size_t size)
    {
#ifdef __aarch64__
      for (; size >= 128; size -= 128, from += 128, to += 128)
      {
        const uint8x16x4_t a = vld1q_u8_x4(from), b = vld1q_u8_x4(from + 64);
        vst1q_u8_x4(to, a);
        vst1q_u8_x4(to + 64, b);
      }
#endif
      memcpy(to, from, size);
    }

    void Log(bool error, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
    void Log(bool error, const char *fmt, ...)
    {
      char text[512];
      va_list list;
      va_start(list, fmt);
      vsnprintf(text, sizeof(text), fmt, list);
      va_end(list);
      if (s_callbacks.log)
        s_callbacks.log(text, error);
    }

    // Reads better than 0x..., and is what the makers of homebrew ask for
    std::string Code(Result rc)
    {
      char text[48];
      snprintf(text, sizeof(text), "2%03u-%04u, 0x%X", R_MODULE(rc), R_DESCRIPTION(rc), rc);
      return text;
    }

    // The player whose name the other console sees: the one the game was
    // started with. Without an answer the system asks.
    AccountUid HostUser()
    {
      AccountUid user = {}, all[ACC_USER_LIST_SIZE] = {};
      if (R_FAILED(accountInitialize(AccountServiceType_Application)))
        return user;
      s32 count = 0;
      const char *from = "the start of the game";
      if (R_FAILED(accountGetPreselectedUser(&user)) || !accountUidIsValid(&user))
      {
        from = "the last one who played";
        user = {};
        if (R_FAILED(accountGetLastOpenedUser(&user)) || !accountUidIsValid(&user))
        {
          user = {};
          from = "the only one there is";
          if (R_SUCCEEDED(accountListAllUsers(all, ACC_USER_LIST_SIZE, &count)) && count == 1)
            user = all[0];
          else
            from = "the system will ask";
        }
      }
      accountExit();
      Log(false, "User: %s", from);
      return user;
    }

    // Two consoles find each other by radio, without a network: it only has to
    // be on (Airplane Mode). -1: the system does not say.
    int WirelessOn()
    {
      if (R_FAILED(nifmInitialize(NifmServiceType_User)))
        return -1;
      bool on = false;
      const Result rc = nifmIsWirelessCommunicationEnabled(&on);
      nifmExit();
      return R_FAILED(rc) ? -1 : on ? 1 : 0;
    }

    /*
     * Controls
     */
    PadLayout::Hold HoldOf(u32 style)
    {
      if (style & (HidNpadStyleTag_NpadFullKey | HidNpadStyleTag_NpadHandheld | HidNpadStyleTag_NpadJoyDual))
        return PadLayout::Pair;
      return style & HidNpadStyleTag_NpadJoyLeft ? PadLayout::LeftAlone :
             style & HidNpadStyleTag_NpadJoyRight ? PadLayout::RightAlone : PadLayout::Pair;
    }

    float Axis(s32 v) { return std::clamp(float(v) / float(JOYSTICK_MAX), -1.0f, 1.0f); }

    // Returns false if the sample was just being written: the last one stays
    bool ReadPad(GuestPad &pad)
    {
      GuestPad now = {};
      for (const HidNpadIdType id : { HidNpadIdType_No1, HidNpadIdType_Handheld, HidNpadIdType_No2 })
      {
        StplGuestNpadState state = {};
        const Result rc = stplGetGuestNpadState(0, id, &state);
        if (R_FAILED(rc))
          return false;
        if (!state.style || !(state.state.attributes & HidNpadAttribute_IsConnected))
          continue;
        const PadLayout::Hold hold = HoldOf(state.style);
        const HidAnalogStickState &own = hold == PadLayout::RightAlone ? state.state.analog_stick_r : state.state.analog_stick_l;
        now.connected = true;
        now.hold = hold;
        now.held = state.state.buttons;
        now.stickX = Axis(own.x);
        now.stickY = Axis(own.y);
        if (hold == PadLayout::Pair)
        {
          now.rightX = Axis(state.state.analog_stick_r.x);
          now.rightY = Axis(state.state.analog_stick_r.y);
        }
        break;
      }
      pad = now;
      return true;
    }

    /*
     * Sound
     */
    constexpr u32 kChunk = 240;               // 5 ms
    struct
    {
      SoundPace pace;
      std::vector<int16_t> left;              // made, but not taken yet
      u32 capacity = 0, mostFilled = 0;
      unsigned frames = 0, errors = 0;
      Result last = 0;
    } s_sound;

    void SendSound()
    {
      u32 room = 0;
      Result rc = 0;
      if (!s_sound.capacity)
      {
        rc = stplGetGuestAudioCapacity(&s_sound.capacity);
        if (R_SUCCEEDED(rc))
          Log(false, "Sound for the other console: the system's queue holds %u frames", unsigned(s_sound.capacity));
      }
      if (R_SUCCEEDED(rc))
        rc = stplGetGuestAudioFreeFrames(0, &room);
      const u32 filled = s_sound.capacity > room ? s_sound.capacity - room : 0;
      s_sound.mostFilled = std::max(s_sound.mostFilled, filled);
      u32 due = s_sound.pace.Due(armTicksToNs(armGetSystemTick()), filled, s_sound.capacity);
      while (R_SUCCEEDED(rc) && due && room)
      {
        if (s_sound.left.empty())
        {
          s_sound.left.resize(kChunk * 2);
          s_callbacks.sound(s_sound.left.data(), kChunk);
        }
        u32 written = 0;
        const u32 frames = std::min({ u32(s_sound.left.size() / 2), room, due });
        rc = stplWriteGuestAudio(0, s_sound.left.data(), frames, &written);
        written = std::min(written, frames);
        if (R_FAILED(rc) || !written)
          break;
        s_sound.left.erase(s_sound.left.begin(), s_sound.left.begin() + written * 2);
        s_sound.pace.Sent(written);
        s_sound.frames += written;
        due -= written;
        room -= written;
      }
      if (R_FAILED(rc))
      {
        if (s_sound.errors++ == 0 || rc != s_sound.last)
          Log(true, "Sound for the other console: %s", Code(rc).c_str());
        s_sound.last = rc;
      }
    }

    /*
     * The thread that serves the session. Everything of the system's service
     * is used from here once it runs.
     */
    struct { unsigned shown = 0, errors = 0; double ms = 0.0, most = 0.0; } s_shown;
    std::mutex s_shownMutex;

    void Serve()
    {
      SwitchPinCurrentThread(2);              // with the sound of the first cabinet
      svcSetThreadPriority(CUR_THREAD_HANDLE, 0x2B);
      s_sound = {};
      GuestPad pad = {};
      bool hadPad = false;
      u32 before = 0;
      Result lastError = 0;
      unsigned turn = 0, missed = 0;
      u64 reported = armGetSystemTick();
      while (!s_stop)
      {
        if (turn++ % 4 == 0)
        {
          const Result rc = gameshareHostUpdate(&s_host);
          const u32 guests = gameshareHostGetGuests(&s_host);
          if (guests != before || (R_FAILED(s_host.connection_result) && s_host.connection_result != lastError))
          {
            Log(false, "Other consoles connected: %u (mask %X), last connection result %s", unsigned(__builtin_popcount(guests)), guests, Code(s_host.connection_result).c_str());
            if (guests & 1)
            {
              char name[STPL_NICKNAME_LENGTH + 1] = {};
              if (R_SUCCEEDED(stplGetGuestNickname(0, name)))
              {
                std::lock_guard<std::mutex> lock(s_nameMutex);
                s_name = name;
              }
            }
            before = guests;
            lastError = s_host.connection_result;
          }
          if (R_FAILED(rc) && rc != lastError)
          {
            Log(true, "The state of the connection: %s", Code(rc).c_str());
            lastError = rc;
          }
          s_connected = (guests & 1) != 0;
        }
        if (s_connected)
        {
          if (!ReadPad(pad))
            missed++;
          SendSound();
        }
        else
        {
          pad = GuestPad();                   // lets go of everything
          s_sound.pace.Stop();
        }
        if (pad.connected && !hadPad)
        {
          static const char *const names[] = { "a pair of Joy-Cons or a Pro Controller", "a left Joy-Con", "a right Joy-Con" };
          Log(false, "The other player has %s", names[std::clamp(pad.hold, 0, 2)]);
        }
        hadPad = pad.connected;
        s_callbacks.pad(&pad);

        const double seconds = double(armTicksToNs(armGetSystemTick() - reported)) / 1e9;
        if (seconds >= 10.0)
        {
          reported = armGetSystemTick();
          std::lock_guard<std::mutex> lock(s_shownMutex);
          Log(false, "Other console: %s; pictures shown %u (%.1f ms each, longest %.1f), %u failed; sound %.1f s in %.1f s (queue up to %u of %u, %u times held, %u times late, %u errors); controls missed %u",
              s_connected ? "connected" : "not connected", s_shown.shown, s_shown.shown ? s_shown.ms / s_shown.shown : 0.0, s_shown.most, s_shown.errors,
              double(s_sound.frames) / SoundPace::kRate, seconds, unsigned(s_sound.mostFilled), unsigned(s_sound.capacity),
              s_sound.pace.TakeHeld(), s_sound.pace.TakeSkipped(), s_sound.errors, missed);
          s_shown = {};
          s_sound.frames = s_sound.errors = 0;
          s_sound.mostFilled = 0;
          missed = 0;
        }
        svcSleepThread(4000000);
      }
    }

    void Present()
    {
      SwitchPinCurrentThread(2);
      int failures = 0;
      bool first = true, dimmed = false;
      GuestScreen::Picture picture;
      std::shared_ptr<const std::vector<uint8_t>> around;
      while (!s_stop)
      {
        {
          std::unique_lock<std::mutex> lock(s_pictureMutex);
          s_pictureCame.wait_for(lock, std::chrono::milliseconds(100), [&] {
            return s_stop || s_fresh || dimmed != s_dim || picture.aroundNumber != s_aroundNumber;
          });
          if (s_stop)
            break;
          if (s_fresh)
          {
            std::swap(s_ready, s_showing);
            s_fresh = false;
          }
          else if (first || (dimmed == s_dim && picture.aroundNumber == s_aroundNumber))
            continue;                         // nothing new. Paused: the last one again, darker.
          around = s_around;
          picture.aroundNumber = s_aroundNumber;
        }
        const Columns &columns = s_columns[s_showing];
        dimmed = s_dim;
        picture.pixels = s_buffers[s_showing].data();
        picture.x = columns.x;
        picture.width = columns.width;
        picture.flipped = columns.flipped;
        picture.dim = dimmed;
        picture.around = around ? around->data() : nullptr;
        const u64 from = armGetSystemTick();
        const Result rc = s_screen->Show(picture);
        const double ms = double(armTicksToNs(armGetSystemTick() - from)) / 1e6;
        if (R_SUCCEEDED(rc))
        {
          if (first)
            Log(false, "The other console shows its first picture");
          first = false;
          failures = 0;
          std::lock_guard<std::mutex> lock(s_shownMutex);
          s_shown.shown++;
          s_shown.ms += ms;
          s_shown.most = std::max(s_shown.most, ms);
          continue;
        }
        {
          std::lock_guard<std::mutex> lock(s_shownMutex);
          s_shown.errors++;
        }
        if (failures++ == 0)
          Log(true, "Picture for the other console: %s, %s", s_screen->Stage(), Code(rc).c_str());
        if (failures == 20)
        {
          Log(true, "Picture for the other console: given up");
          break;
        }
        svcSleepThread(250000000);
      }
    }

    void CloseWindow()
    {
      if (s_windowOpen)
      {
        nwindowClose(&s_window);
        if (nwindowIsValid(&s_window))    // it stays open if the system refuses
          Log(true, "GameShare: the display for the other console did not close");
      }
      s_windowOpen = false;
    }
  }

  bool Supported()
  {
    return true;
  }

  Outcome Invite(const Callbacks &callbacks, std::string &problem)
  {
    s_callbacks = callbacks;
    s_stop = false;
    s_connected = false;
    s_dim = false;

    // Its display has to be there before the session is made
    Result rc = nwindowCreateForDisplay(&s_window, "player1");
    if (R_FAILED(rc))
    {
      Log(true, "GameShare: no display for the other console: %s", Code(rc).c_str());
      problem = "This console gives no second screen (" + Code(rc) + ").";
      return Outcome::Failed;
    }
    s_windowOpen = true;
    s_screen.reset(new GuestScreen);
    rc = s_screen->Open(&s_window);
    if (R_FAILED(rc))
    {
      Log(true, "GameShare: the display for the other console: %s, %s", s_screen->Stage(), Code(rc).c_str());
      problem = std::string("The picture for the second screen did not work: ") + s_screen->Stage() + " (" + Code(rc) + ").";
      return Outcome::Failed;
    }
    Log(false, "GameShare: the display for the other console is ready");

    GameShareHostConfig config;
    gameshareHostConfigDefault(&config, 1);
    config.mode = StplStreamingMode_SeparateViews;
    config.hold_type = HidNpadJoyHoldType_Horizontal;     // as SDL sets it for this console
    config.sensors = false;
    config.audio = { true, 1.0f, 1.0f, 1.0f };
    config.user = HostUser();
    const int wireless = WirelessOn();
    Log(false, "GameShare: the wireless connection is %s", wireless < 0 ? "in an unknown state" : wireless ? "on" : "off");
    s_hostMade = true;
    rc = gameshareHostCreate(&s_host, &config);
    if (R_FAILED(rc))
    {
      if (rc == GAMESHARE_RESULT_MATCHMAKING_CANCELLED)
      {
        Log(false, "GameShare: cancelled, or nobody joined");
        return Outcome::Cancelled;
      }
      // The system's screen was closed in another way: the service still waits
      // for its end, which libounce only does after a cancellation
      if (s_host.host_initialized && !s_host.session_open)
      {
        stplEndMatchmaking();
        stplReleaseGuestWorkMemory();
      }
      const char *where = !s_host.stpl_initialized ? "the service is not there" : !s_host.host_initialized ? "it could not be set up" :
                          !s_host.session_open ? "the console's GameShare screen" : "the stream did not start";
      Log(true, "GameShare: %s: %s", where, Code(rc).c_str());
      if (wireless == 0 || rc == kNotNow)
      {
        // What the log of 28 December 2026 has: four times this answer while
        // the console had no connection, and none once it was back
        problem = std::string(wireless == 0 ? "The wireless connection of this console is off." : "The console does not allow GameShare at the moment.") +
                  "\n\nHold the HOME button: Airplane Mode has to be off in the quick settings, on both consoles. "
                  "Then come back here and try again. The internet is not needed.\n\n(" + Code(rc) + ")";
        return Outcome::NoWireless;
      }
      problem = std::string("GameShare did not start: ") + where + " (" + Code(rc) + ").";
      return Outcome::Failed;
    }
    Log(false, "GameShare: %d joined, session %08X", int(s_host.joined), s_host.session_id);

    for (std::vector<uint8_t> &buffer : s_buffers)
      buffer.assign(GuestScreen::kPicture, 0);
    s_fresh = false;
    s_around.reset();
    s_aroundNumber = 0;
    s_presenter = std::thread(Present);
    s_service = std::thread(Serve);
    return Outcome::Joined;
  }

  void Picture(const uint8_t *pixels, unsigned x, unsigned width, bool flipped)
  {
    std::lock_guard<std::mutex> writing(s_writeMutex);
    std::vector<uint8_t> &buffer = s_buffers[s_writing];
    if (buffer.size() != GuestScreen::kPicture || s_stop || width > GuestScreen::kWidth || x > GuestScreen::kWidth - width)
      return;
    CopyOut(buffer.data(), pixels, size_t(width) * GuestScreen::kHeight * 4);
    s_columns[s_writing] = { x, width, flipped };
    std::lock_guard<std::mutex> lock(s_pictureMutex);
    std::swap(s_writing, s_ready);
    s_fresh = true;
    s_pictureCame.notify_one();
  }

  void Around(std::vector<uint8_t> picture)
  {
    std::shared_ptr<const std::vector<uint8_t>> around;
    if (picture.size() == GuestScreen::kPicture)
      around = std::make_shared<const std::vector<uint8_t>>(std::move(picture));
    std::lock_guard<std::mutex> lock(s_pictureMutex);
    s_around = std::move(around);
    s_aroundNumber++;
    s_pictureCame.notify_one();
  }

  void Dim(bool dim)
  {
    std::lock_guard<std::mutex> lock(s_pictureMutex);
    s_dim = dim;
    s_pictureCame.notify_one();
  }

  bool Connected()
  {
    return s_connected;
  }

  std::string Name()
  {
    std::lock_guard<std::mutex> lock(s_nameMutex);
    return s_name;
  }

  bool Close()
  {
    if (!s_windowOpen && !s_hostMade)
      return true;
    {
      std::lock_guard<std::mutex> lock(s_pictureMutex);
      s_stop = true;
      s_pictureCame.notify_all();
    }
    if (s_service.joinable())
      s_service.join();
    if (s_presenter.joinable())
      s_presenter.join();
    s_connected = false;

    // In this order: the images, the session, the window
    bool clean = true;
    if (s_screen)
    {
      const Result rc = s_screen->Close();
      if (R_FAILED(rc))
      {
        Log(true, "GameShare: the display was not given back: %s, %s", s_screen->Stage(), Code(rc).c_str());
        s_screen.release();             // still in use: it stays, with its memory
        clean = false;
      }
      s_screen.reset();
    }
    if (s_hostMade)
    {
      Result rc = 0;
      for (int tries = 0; tries < 8; tries++)
      {
        rc = gameshareHostClose(&s_host);
        if (R_VALUE(rc) != MAKERESULT(Module_Libnx, LibnxError_Timeout))
          break;
      }
      if (s_host.work_memory)
      {
        Log(true, "GameShare: the system keeps %u KB: %s", unsigned(s_host.work_memory_size / 1024), Code(rc).c_str());
        clean = false;
      }
      else
        Log(false, "GameShare: the session has ended (%s)", Code(rc).c_str());
      s_hostMade = false;
    }
    if (clean)
      CloseWindow();
    s_windowOpen = false;
    for (std::vector<uint8_t> &buffer : s_buffers)
      std::vector<uint8_t>().swap(buffer);
    s_around.reset();
    return clean;
  }
#else
  // Built with a libounce from before 20 November 2026
  bool Supported() { return false; }
  Outcome Invite(const Callbacks &, std::string &problem)
  {
    problem = "This build was made with a libounce that does not know GameShare.";
    return Outcome::Failed;
  }
  void Picture(const uint8_t *, unsigned, unsigned, bool) {}
  void Around(std::vector<uint8_t>) {}
  void Dim(bool) {}
  bool Connected() { return false; }
  std::string Name() { return ""; }
  bool Close() { return true; }
#endif
}

#endif // __SWITCH2__
