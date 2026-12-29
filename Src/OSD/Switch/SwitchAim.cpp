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
 * SwitchAim.cpp
 *
 * Model3NX2 (December 2026): gyro and Joy-Con mouse aiming. See SwitchAim.h;
 * the arithmetic is in AimMath.h.
 *
 * Which controller, or which half of a pair, belongs to a player comes from
 * SwitchPads. This file reads its motion sensor and mouse sensor.
 */

#ifdef __SWITCH2__

#include "SwitchAim.h"
#include "RawGyro.h"
#include "AimMath.h"
#include "SwitchPads.h"

#include <switch.h>
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace SwitchAim
{
  namespace
  {
    constexpr size_t kMaxSamples = 16;
    constexpr int kUpdatesBeforeRetry = 90;   // 1.5 s without a reading
    constexpr int kMaxMice = 4;               // two Joy-Cons on two controllers
    constexpr int kCalibrationUpdates = 25 * 60;
    constexpr size_t kMostNotes = 240;        // per game

    constexpr double kSettling = 0.6;         // seconds
    // Pointing further than this (degrees) above or below level, a Joy-Con is
    // not pointing at any screen, and centering it does not mean its height
    constexpr float kHighestMiddle = 35.0f;
    // A controller on a table lies flat, but for the bumps of its triggers
    constexpr float kMostLevel = 15.0f;

    // How still a controller must be. On its own it has to lie on something;
    // when the player says so, it only has to be about still.
    constexpr AimMath::Rest::Limits kResting = { 0.30f, 0.006f, 1.5f };
    // The first second still has the hand and the table in it.
    constexpr AimMath::Rest::Limits kAsked = { 1.2f, 0.025f, 1.0f };
    // The readings as they are have three times the noise of the system's: half
    // a degree per second. A second of them is only good to about 0.04, which
    // is 2 degrees of drift in a minute, so there have to be several.
    constexpr AimMath::Rest::Limits kRawResting = { 1.2f, 0.010f, 1.0f };
    constexpr float kAskedParts = 4.0f, kUnaskedParts = 5.0f;
    // On something soft, or that shakes, the readings are four times as uneven.
    // Such a second counts for half.
    constexpr float kEvenGyro = 0.30f, kEvenAccel = 0.0020f;
    // The zero point does not jump: a new measurement that is this close to the
    // one before (degrees per second) is averaged with it. The old one counts
    // for so many seconds.
    constexpr float kClose = 0.12f;
    constexpr float kOldAsked = 2.0f, kOldUnasked = 6.0f;
    // What it reports in the hand and not on a table: AimMath::HandError
    constexpr float kMostHand = AimMath::HandError::kMost;
    constexpr float kMostParts = 60.0f;       // after that, new ones count for 1/60
    constexpr float kMostChange = 0.8f;       // degrees per second, without being asked
    constexpr float kSame = 0.25f;            // degrees per second two parts may differ
    constexpr float kSilent = 1.0f;           // seconds of exactly 0: the system has found a new zero
    constexpr float kNoSilence = 6.0f;        // seconds: it does not do that, then

    const char *const kSensorNames[kSensors] = { "handheld", "Pro Controller", "left Joy-Con", "right Joy-Con",
                                                 "Pro Controller 2", "left Joy-Con 2", "right Joy-Con 2" };

    // One Joy-Con's mouse
    struct MouseSensor
    {
      u64 handle = 0;
      u64 lastSample = 0;
      u32 buttons = 0;
    };

    struct Player
    {
      AimMath::Aim aim;

      // Gyro
      bool sensorOn = false;
      HidSixAxisSensorHandle sensor = {};
      Sensor kind = Handheld;
      u64 lastSample = 0;
      AimMath::Vec3 lastRate = {};
      u64 readings = 0, missed = 0;   // for the log
      double readingTime = 0.0;
      bool settled = false;
      double sinceCenter = 0.0;       // seconds
      bool astray = false;            // readings are missing since then
      bool lost = false;              // the same, until TakeLost()

      // What the shots at the target tell about the gyro
      AimMath::HandError hand;
      double passed = 0.0;            // aim.InHand() at the last shot

      // The zero point
      AimMath::Rest rest;
      AimMath::Vec3 restedAt = {};    // the last time it lay still, waiting to be confirmed
      bool rested = false;
      float parts = 0.0f;             // seconds that are averaged in restedAt
      Zero before;                    // the zero point from before it was put down
      bool improves = false;          // a calibration that goes on while it lies there
      bool found = false;             // a zero point the settings do not have yet
      bool calibrating = false, calibrated = false;
      bool lying = false;             // calibrating: the first second is over
      float still = 0.0f;             // calibrating: seconds it has lain still
      float silenced = 0.0f;          // seconds the system has reported exactly 0
      AimMath::Vec3 lies = {};        // the acceleration meanwhile
      bool own = false;               // the system's correction is kept out of it
      bool raw = false;               // ... entirely: the readings are as they are
      bool cannot = false;            // ... which it refused
      bool trying = false;            // own, but there is no zero point yet
      float wait = 0.0f;              // seconds until readings can be trusted after a change
      u64 zeros = 0;                  // readings that were exactly 0, for the log
      bool gyroLive = false;          // real readings are arriving
      int silentUpdates = 0;

      // Mouse
      MouseSensor mice[kMaxMice];
      int mouseCount = 0;
      bool mouseLive = false;         // moved as a mouse at least once
      bool mouseButton = false;
    };

    Settings s_settings;
    Player s_players[kPlayers];
    PadPointer s_pointer;             // keeps the system's mouse service open
    bool s_miceOn = false;
    bool s_askedForSensors = false;
    bool s_stopAtExit = false;
    bool s_noRaw = false;             // the system does not give the readings as they are
    Zero s_zero[kSensors];            // in use now: from the settings, or found since
    Calibration s_calibration = Calibration::Off;
    int s_calibrationUpdates = 0;
    std::vector<std::string> s_notes;
    size_t s_noteCount = 0;
    enum class Remind { No, Now, Done } s_remind = Remind::No;

    void Note(const char *format, ...)
    {
      if (s_noteCount >= kMostNotes)
        return;
      s_noteCount++;
      char text[400];
      va_list args;
      va_start(args, format);
      vsnprintf(text, sizeof(text), format, args);
      va_end(args);
      s_notes.push_back(text);
    }

    /*
     * The system has a correction of its own for a gyro that does not report 0
     * at rest. When the controller hardly turns for a moment it takes what the
     * gyro says for the new zero. That is right on a table. But a steady hand
     * that follows something slow looks just the same: the aim stops, and drifts
     * the other way afterwards, until the next quiet moment puts it right.
     *
     * And each time the controller lies still it finds a slightly different
     * zero, about 0.1 degrees per second off. A zero point that was measured
     * before that is wrong afterwards: it corrects too much.
     *
     * So there are three ways, from the best to the last resort:
     * - The readings as they are (RawGyro) and a zero point measured by us.
     * - "Tight", the strictest of the system's three settings, and no zero point
     *   of ours: letting the controller lie makes the system find a new one.
     * - As usual, for a controller that was never calibrated.
     */
    void SetOwnCorrection(int index, bool own, bool raw)
    {
      Player &p = s_players[index];
      raw = own && raw && !s_noRaw;
      if (raw != p.raw)
      {
        bool is = false;
        const Result set = RawGyro::Set(p.sensor, raw);
        const Result got = RawGyro::Get(p.sensor, &is);
        p.raw = R_SUCCEEDED(set) && R_SUCCEEDED(got) && is;
        if (raw && !p.raw)
        {
          s_noRaw = true;
          Note("Aim: player %d: the system does not give the readings as they are (0x%x, 0x%x, %d)", index + 1, set, got, int(is));
        }
      }
      const HidGyroscopeZeroDriftMode wanted = own ? HidGyroscopeZeroDriftMode_Tight : HidGyroscopeZeroDriftMode_Standard;
      HidGyroscopeZeroDriftMode mode = HidGyroscopeZeroDriftMode_Standard;
      const Result set = hidSetGyroscopeZeroDriftMode(p.sensor, wanted);
      const Result got = hidGetGyroscopeZeroDriftMode(p.sensor, &mode);
      p.own = own && (p.raw || (R_SUCCEEDED(set) && R_SUCCEEDED(got) && mode == HidGyroscopeZeroDriftMode_Tight));
      p.cannot = own && !p.own;
      p.wait = 0.5f;
      p.rest.Reset();
      p.rested = p.lying = false;
      p.still = p.silenced = p.parts = 0.0f;
      p.improves = false;
      if (p.cannot)
        Note("Aim: player %d: the system keeps its own correction (0x%x, 0x%x, %d)", index + 1, set, got, int(mode));
    }

    void UseZero(Player &p)
    {
      const Zero &zero = s_zero[p.kind];
      if (zero.known && p.own)
      {
        // Measured on the readings as they are, it is only good for those
        const float k = zero.raw == p.raw ? 1.0f / 360.0f : 0.0f;
        p.aim.SetZero({ zero.x * k, zero.y * k, zero.z * k }, true, p.raw && zero.raw ? zero.hand : 0.0f);
      }
      else
        p.aim.SetZero({ 0.0f, 0.0f, 0.0f }, false);
    }

    void TimeInHand(Player &p)
    {
      p.hand.Pass(p.aim.InHand() - p.passed);
      p.passed = p.aim.InHand();
    }

    // Another gyro, or another zero point for it: with what is known of it
    void ForgetShots(Player &p)
    {
      const Zero &zero = s_zero[p.kind];
      p.hand.Reset(zero.hand, zero.hand != 0.0f);
      p.passed = p.aim.InHand();
    }

    void KeepZero(Player &p, const AimMath::Vec3 &zero, float level)
    {
      Zero &z = s_zero[p.kind];
      const Zero before = z;
      z.x = zero.x * 360.0f;
      z.y = zero.y * 360.0f;
      z.z = zero.z * 360.0f;
      z.level = level;
      z.known = p.own;
      z.raw = p.raw;
      // What it reports in the hand is known from playing. A new measurement on
      // the table does not change that, only how far the two are apart.
      if (z.hand != 0.0f && before.raw && z.raw)
      {
        TimeInHand(p);
        p.hand.Shift(before.z - z.z);
        z.hand = p.hand.Error();
      }
      p.trying = false;
      UseZero(p);
    }

    const char *Corrector(const Player &p)
    {
      return p.raw ? "this program alone" : p.own ? "the system at rest" : "the system";
    }

    // As the zero point in use asks for
    void ChooseCorrection(int index)
    {
      Player &p = s_players[index];
      const bool own = s_zero[p.kind].known, raw = own && s_zero[p.kind].raw && !s_noRaw;
      p.trying = false;
      if ((p.own != own && !(own && p.cannot)) || p.raw != raw)
        SetOwnCorrection(index, own, raw);
      UseZero(p);
    }

    bool IsJoyCon(Sensor kind)
    {
      return kind == LeftJoyCon || kind == RightJoyCon || kind == LeftJoyCon2 || kind == RightJoyCon2;
    }

    // Without the player asking for it: the game starts, a controller is
    // swapped. It may be held in any way just then.
    void CenterUnasked(Player &p)
    {
      const Zero &zero = s_zero[p.kind];
      if (IsJoyCon(p.kind) && p.sensorOn)
        p.aim.CenterAtHeight(zero.middleKnown ? zero.middle : zero.level);
      else
        p.aim.Center();
      p.sinceCenter = 0.0;
      p.astray = false;
    }

    // With the one from before, if they are about the same
    AimMath::Vec3 WithOld(const Player &p, const AimMath::Vec3 &zero, float old)
    {
      const Zero &b = p.before;
      const AimMath::Vec3 before = { b.x / 360.0f, b.y / 360.0f, b.z / 360.0f }, change = AimMath::Minus(zero, before);
      if (!p.raw || !b.known || !b.raw || AimMath::Length(change) * 360.0f > kClose)
        return zero;
      return AimMath::Sum(before, AimMath::Scaled(change, p.parts / (p.parts + old)));
    }

    // It lies there. Lying on its back, and about flat: that is what flat means
    void FinishCalibration(int index, const AimMath::Vec3 &zero, const AimMath::Vec3 &lies, const char *how)
    {
      Player &p = s_players[index];
      const float level = AimMath::TipHeight(lies);
      const bool flat = lies.z < -0.9f && std::fabs(level) < kMostLevel;
      KeepZero(p, zero, flat ? level : s_zero[p.kind].level);
      p.calibrated = true;
      p.improves = p.raw;
      p.found = false;                // the caller saves it
      p.rested = p.lying = false;
      const float turned = p.aim.Turn();
      const double since = p.sinceCenter;
      CenterUnasked(p);
      Note("Aim: player %d: put down %.0f s after it was centered, turned %.1f degrees to the %s", index + 1, since,
           std::fabs(turned), turned > 0.0f ? "left" : "right");
      Note("Aim: player %d: it lay with its tip %.1f degrees up (%.2f, %.2f, %.2f g)", index + 1, level, lies.x, lies.y, lies.z);
      Note("Aim: player %d: %s calibrated, zero point %s, noise %.2f, shake %.4f, from %.0f s%s", index + 1, kSensorNames[p.kind], ZeroText(s_zero[p.kind]).c_str(),
           p.rest.Noise(), p.rest.Shake(), p.parts, how);
    }

    // A zero point that was found without being asked for
    void FoundZero(int index, const AimMath::Vec3 &zero)
    {
      Player &p = s_players[index];
      const Zero before = s_zero[p.kind];
      KeepZero(p, zero, before.level);
      const Zero &now = s_zero[p.kind];
      p.found |= now.known && now.raw;
      if (!before.known || before.raw != now.raw || std::fabs(before.x - now.x) + std::fabs(before.y - now.y) + std::fabs(before.z - now.z) > 0.05f)
        Note("Aim: player %d: %s lay still, zero point %s (was %s)", index + 1, kSensorNames[p.kind], ZeroText(now).c_str(), ZeroText(before).c_str());
    }

    // The system reports exactly 0: it has found that the controller lies still,
    // and what the gyro says just now is its new zero
    void WhileSilent(int index, const AimMath::Vec3 &accel, float seconds, bool asked)
    {
      Player &p = s_players[index];
      const float before = p.silenced;
      p.silenced += seconds;
      p.lies = before == 0.0f ? accel : AimMath::Sum(p.lies, AimMath::Scaled(AimMath::Minus(accel, p.lies), 0.02f));
      p.still += seconds;
      if (p.silenced < 0.5f)
        return;
      if (p.raw)
      {
        s_noRaw = true;
        Note("Aim: player %d: the system still corrects the readings", index + 1);
        SetOwnCorrection(index, true, false);
        return;
      }
      if (!asked && !p.own && !p.cannot)
      {
        SetOwnCorrection(index, true, true);        // a chance to measure it ourselves
        p.trying = p.own;
        return;
      }
      if (p.silenced < kSilent || before >= kSilent || !p.own)
        return;
      p.rest.Reset();
      if (asked)
        FinishCalibration(index, { 0.0f, 0.0f, 0.0f }, p.lies, ", by the system");
      else
        FoundZero(index, { 0.0f, 0.0f, 0.0f });
    }

    // Looks for a controller that lies still
    void WatchForRest(int index, const AimMath::Vec3 &rate, const AimMath::Vec3 &accel, float seconds)
    {
      Player &p = s_players[index];
      const bool asked = p.calibrating && !p.calibrated;
      if (p.wait > 0.0f)
      {
        p.wait -= seconds;
        return;
      }
      if (rate.x == 0.0f && rate.y == 0.0f && rate.z == 0.0f)
      {
        WhileSilent(index, accel, seconds, asked);
        return;
      }
      p.silenced = 0.0f;
      if (!asked && p.cannot)
        return;                       // the system sees to it
      p.still += seconds;
      const bool first = asked && !p.lying;
      if (!p.rest.Add(rate, accel, seconds, first ? kAsked : p.raw ? (asked ? AimMath::Rest::Limits{ kAsked.gyro, kAsked.accel, 1.0f } : kRawResting) : asked ? kAsked : kResting))
      {
        if (p.rest.Seconds() == 0.0f)
        {
          p.rested = p.lying = p.improves = false;      // it moved
          p.still = p.parts = 0.0f;
          if (p.trying && !asked)
            ChooseCorrection(index);  // too early: back to what it was
        }
        return;
      }
      const AimMath::Vec3 zero = p.rest.Zero();
      if (first)
      {
        p.lying = true;
        p.parts = 0.0f;
        return;
      }
      if (!asked && !p.raw)
      {
        // It lies there: a chance to measure it ourselves. More than this is
        // no error of the system's, but a slow movement.
        if ((!s_noRaw || !p.own) && AimMath::Length(zero) * 360.0f < 0.6f)
        {
          SetOwnCorrection(index, true, true);
          p.trying = p.own;
        }
        return;
      }
      const float g = AimMath::Length(p.rest.Accel());
      if (p.raw && (g < 0.85f || g > 1.15f))
      {
        s_noRaw = true;               // then who knows what the gyro's are
        Note("Aim: player %d: the readings as they are cannot be used (%.2f g)", index + 1, g);
        SetOwnCorrection(index, true, false);
        return;
      }

      // The average of all the seconds it has lain there. One that is
      // different is a slow movement after all.
      if (p.parts > 0.0f && AimMath::Length(AimMath::Minus(zero, p.restedAt)) * 360.0f > (asked ? 2.0f * kSame : 1.4f * kSame))
      {
        p.parts = 0.0f;
        p.improves = false;
      }
      const float counts = !p.raw || (p.rest.Noise() < kEvenGyro && p.rest.Shake() < kEvenAccel) ? 1.0f : 0.5f;
      if (p.parts == 0.0f)
      {
        p.restedAt = zero;
        p.before = s_zero[p.kind];
      }
      p.parts = std::min(p.parts + counts, kMostParts);
      p.restedAt = AimMath::Sum(p.restedAt, AimMath::Scaled(AimMath::Minus(zero, p.restedAt), counts / p.parts));
      p.rested = true;
      if (asked)
      {
        // Without the readings as they are, what the system does next counts
        if (p.raw ? p.parts >= kAskedParts : !p.own || p.still >= kNoSilence)
          FinishCalibration(index, WithOld(p, p.restedAt, kOldAsked), p.rest.Accel(), "");
      }
      else if (p.improves || p.parts >= kUnaskedParts)
      {
        // Getting warm does not change it by much. A slow, steady movement does.
        const Zero &known = s_zero[p.kind];
        const AimMath::Vec3 change = AimMath::Minus(AimMath::Scaled(p.restedAt, 360.0f), { known.x, known.y, known.z });
        if (!known.known || !known.raw || AimMath::Length(change) < kMostChange)
          FoundZero(index, WithOld(p, p.restedAt, kOldUnasked));
      }
    }

    // The player points at the target. What does that tell about the gyro?
    void LearnFromShot(int index)
    {
      Player &p = s_players[index];
      Zero &zero = s_zero[p.kind];
      if (!p.raw || !zero.raw || p.calibrating)
        return;
      const double seconds = p.aim.InHand() - p.passed;
      TimeInHand(p);
      const float before = zero.hand;
      const bool learned = p.hand.Shot(p.aim.Turned());
      if (learned)
      {
        zero.hand = p.hand.Error();
        p.aim.SetHand(zero.hand);
        p.found = true;
      }
      Note("Aim: player %d: shot %d at the target after %.0f s in the hand, %.1f degrees from where it was expected%s; in the hand it reports %.3f more than on the table (+-%.3f, was %.3f)",
           index + 1, p.hand.Shots(), seconds, p.hand.Off(), learned ? "" : " (the first, or the player has moved)", zero.hand, p.hand.Unsure(), before);
    }

    void UpdateCalibration()
    {
      if (s_calibration != Calibration::Running)
        return;
      bool all = true, any = false;
      for (const Player &p : s_players)
      {
        all &= !p.calibrating || p.calibrated;
        any |= p.calibrated;
      }
      if (all)
        s_calibration = Calibration::Finished;
      else if (++s_calibrationUpdates > kCalibrationUpdates)
        s_calibration = any ? Calibration::Finished : Calibration::Failed;
    }

    void StopSensor(Player &p)
    {
      if (p.sensorOn)
      {
        if (p.raw)
          RawGyro::Set(p.sensor, false);
        hidResetGyroscopeZeroDriftMode(p.sensor);
        hidStopSixAxisSensor(p.sensor);
      }
      p.own = p.raw = p.cannot = p.trying = false;
      p.wait = 0.0f;
      p.sensorOn = false;
      p.gyroLive = false;
      p.silentUpdates = 0;
      p.lastSample = 0;
      p.rest.Reset();
      p.rested = false;
      p.astray = p.lost = false;
    }

    void ForgetMice(Player &p)
    {
      p.mouseCount = 0;
      p.mouseLive = false;
      p.mouseButton = false;
    }

    // The controllers that belong to a player
    int PadIds(int index, HidNpadIdType (&ids)[2])
    {
      const bool shared = SwitchPads::Get(index).shared;    // both players are on one pair
      ids[0] = index == 0 || shared ? HidNpadIdType_No1 : HidNpadIdType_No2;
      ids[1] = HidNpadIdType_Handheld;
      return index == 0 && !shared ? 2 : 1;
    }

    // The sensor of the controller the player holds now. Two loose Joy-Cons
    // have one each, left then right. If one player has both, the right one
    // aims, as it has the trigger.
    bool FindSensor(int index, HidSixAxisSensorHandle &handle, Sensor &kind)
    {
      HidNpadIdType ids[2];
      const int idCount = PadIds(index, ids);
      const SwitchPads::View &view = SwitchPads::Get(index);
      static const u32 styles[] = { HidNpadStyleTag_NpadFullKey, HidNpadStyleTag_NpadJoyDual,
                                    HidNpadStyleTag_NpadJoyRight, HidNpadStyleTag_NpadJoyLeft,
                                    HidNpadStyleTag_NpadHandheld };
      for (int i = 0; i < idCount; i++)
      {
        const u32 set = hidGetNpadStyleSet(ids[i]);
        for (u32 s : styles)
        {
          if (!(set & s))
            continue;
          const s32 count = s == HidNpadStyleTag_NpadJoyDual ? 2 : 1;
          HidSixAxisSensorHandle handles[2];
          if (R_FAILED(hidGetSixAxisSensorHandles(handles, count, ids[i], HidNpadStyleTag(s))))
            continue;
          const bool left = s == HidNpadStyleTag_NpadJoyLeft || (count == 2 && view.shared && view.hold == PadLayout::LeftAlone);
          handle = handles[left ? 0 : count - 1];
          const bool second = ids[i] == HidNpadIdType_No2;
          kind = s == HidNpadStyleTag_NpadHandheld ? Handheld :
                 s == HidNpadStyleTag_NpadFullKey ? (second ? ProController2 : ProController) :
                 left ? (second ? LeftJoyCon2 : LeftJoyCon) : (second ? RightJoyCon2 : RightJoyCon);
          return true;
        }
      }
      return false;
    }

    // Follows a controller that was connected, swapped or attached
    void TrackSensor(int index)
    {
      Player &p = s_players[index];
      HidSixAxisSensorHandle handle;
      Sensor kind;
      if (!FindSensor(index, handle, kind))
      {
        StopSensor(p);
        return;
      }
      if (p.sensorOn && p.sensor.type_value == handle.type_value)
        return;
      StopSensor(p);
      const Result rc = hidStartSixAxisSensor(handle);
      if (R_FAILED(rc))
      {
        fprintf(stderr, "Aim: player %d: could not start the gyro (0x%x)\n", index + 1, rc);
        return;
      }
      p.sensor = handle;
      p.sensorOn = true;
      p.kind = kind;
      p.readings = p.missed = p.zeros = 0;
      p.readingTime = 0.0;
      p.settled = false;
      p.aim.ResetGravity();
      SetOwnCorrection(index, s_zero[kind].known, s_zero[kind].raw);
      UseZero(p);
      ForgetShots(p);
      Note("Aim: player %d: gyro of the %s, zero point %s, corrected by %s", index + 1, kSensorNames[kind],
           ZeroText(s_zero[kind]).c_str(), Corrector(p));
    }

    // The system can leave the sensors silent for a program that was not
    // started like a game. Ask for them once, as libounce's own helper does.
    void AskForSensors()
    {
      if (s_askedForSensors)
        return;
      s_askedForSensors = true;
      Result rc = hidsysInitialize();
      if (R_SUCCEEDED(rc))
      {
        rc = hidsysSetAppletResourceUserId();
        hidsysExit();
      }
      fprintf(stderr, "Aim: no gyro readings yet, asked the system for them (0x%x)\n", rc);
    }

    void UpdateGyro(int index)
    {
      Player &p = s_players[index];
      TrackSensor(index);
      if (!p.sensorOn)
        return;

      HidSixAxisSensorState states[kMaxSamples];
      const size_t count = hidGetSixAxisSensorStates(p.sensor, states, kMaxSamples);   // newest first
      bool fresh = false;
      for (size_t i = count; i-- > 0;)
      {
        const HidSixAxisSensorState &s = states[i];
        if (s.sampling_number <= p.lastSample)
          continue;
        // Exactly (0,0,-1) and no rotation is what a silent sensor reports
        const bool silent = s.acceleration.x == 0.0f && s.acceleration.y == 0.0f && s.acceleration.z == -1.0f &&
                            s.angular_velocity.x == 0.0f && s.angular_velocity.y == 0.0f && s.angular_velocity.z == 0.0f;
        const u64 steps = p.lastSample ? s.sampling_number - p.lastSample : 0;
        p.lastSample = s.sampling_number;
        if (silent)
          continue;
        fresh = true;
        const AimMath::Vec3 rate = { s.angular_velocity.x, s.angular_velocity.y, s.angular_velocity.z };
        const AimMath::Vec3 accel = { s.acceleration.x, s.acceleration.y, s.acceleration.z };
        const AimMath::Vec3 before = p.lastRate;
        p.lastRate = rate;
        if (steps == 0)
          continue;
        float seconds = float(double(s.delta_time) / 1e9);
        if (!(seconds > 0.0002f && seconds < 0.05f))
          seconds = 0.005f;

        const bool handheld = p.kind == Handheld;
        const float sensitivity = handheld ? s_settings.handheldSensitivity : s_settings.gyroSensitivity;
        auto move = [&](const AimMath::Vec3 &r, float t) {
          // While its zero point is being found it lies still
          p.aim.Gyro(p.trying && AimMath::Length(r) * 360.0f < 4.0f ? AimMath::Vec3{ 0.0f, 0.0f, 0.0f } : r, accel, t, sensitivity, s_settings.gyroInvertX, s_settings.gyroInvertY);
        };
        // The system keeps the last 16 readings only. After a slow frame, what
        // is missing was about halfway between the ones before and after it.
        const float gap = float(steps - 1) * seconds;
        if (steps > 1 && gap >= 0.5f)
        {
          if (p.settled)
            Note("Aim: player %d: no readings for %.1f s", index + 1, gap);
          p.astray = true;
          p.lost |= gap >= 1.0f;
          p.hand.Lost();
        }
        if (steps > 1 && gap < 0.5f)
          move(AimMath::Scaled(AimMath::Sum(before, rate), 0.5f), gap);
        if (steps > 1)
          p.rest.Reset();
        move(rate, seconds);
        WatchForRest(index, rate, accel, seconds);
        p.readings++;
        p.zeros += rate.x == 0.0f && rate.y == 0.0f && rate.z == 0.0f;
        p.missed += steps - 1;
        p.readingTime += seconds;
        p.sinceCenter += double(gap) + seconds;
      }

      if (fresh)
      {
        // The first readings can be from before the sensor was switched on, and
        // the vertical needs a moment
        if (p.readingTime < kSettling)
          CenterUnasked(p);
        else if (!p.settled)
        {
          p.settled = true;
          if (s_remind == Remind::No && !s_zero[p.kind].known)
            s_remind = Remind::Now;
          Note("Aim: player %d: the gyro answers, its tip points %.0f degrees up", index + 1, p.aim.TipHeight());
        }
        p.gyroLive = true;
        p.silentUpdates = 0;
      }
      else if (!p.gyroLive && ++p.silentUpdates == kUpdatesBeforeRetry)
        AskForSensors();
    }

    // Adds up the movement of the player's Joy-Con, or of both if the player
    // has a pair
    void UpdateMouse(int index, bool hold)
    {
      Player &p = s_players[index];
      p.mouseButton = false;
      if (!s_miceOn)
        return;

      const SwitchPads::View &view = SwitchPads::Get(index);
      HidNpadIdType ids[2];
      const int idCount = PadIds(index, ids);
      MouseSensor mice[kMaxMice];
      int count = 0;
      s64 moveX = 0, moveY = 0;
      for (int i = 0; i < idCount; i++)
      {
        HidNmouseHandle handles[HID_NMOUSE_HANDLES_PER_NPAD];
        s32 found = 0;
        if (R_FAILED(hidGetNmouseHandles(handles, HID_NMOUSE_HANDLES_PER_NPAD, ids[i], &found)))
          continue;
        for (s32 h = 0; h < found && count < kMaxMice; h++)
        {
          u32 types = 0;
          if (view.shared &&
              (R_FAILED(hidGetNmouseTypeSet(handles[h], &types)) ||
               !(types & (view.hold == PadLayout::LeftAlone ? HidNmouseType_JoyLeft : HidNmouseType_JoyRight))))
            continue;

          MouseSensor m;
          m.handle = handles[h].handle;
          bool known = false;
          for (int k = 0; k < p.mouseCount; k++)
          {
            if (p.mice[k].handle == m.handle)
            {
              m = p.mice[k];
              known = true;
            }
          }

          HidNmouseStateWithDelta states[kMaxSamples];
          size_t samples = 0;
          if (R_SUCCEEDED(hidGetNmouseStatesWithDelta(handles[h], states, kMaxSamples, &samples)) && samples > 0)
          {
            for (size_t s = 0; known && s < samples && states[s].sampling_number > m.lastSample; s++)    // newest first
            {
              moveX += states[s].delta_x;
              moveY += states[s].delta_y;
            }
            m.lastSample = states[0].sampling_number;
            m.buttons = states[0].buttons;
          }
          p.mouseButton |= (m.buttons & HidMouseButton_Left) != 0;
          mice[count++] = m;
        }
      }
      for (int k = 0; k < count; k++)
        p.mice[k] = mice[k];
      p.mouseCount = count;

      if (hold || (!moveX && !moveY))
        return;
      if (!p.mouseLive)
        fprintf(stderr, "Aim: player %d: Joy-Con mouse on\n", index + 1);
      p.mouseLive = true;
      p.aim.Mouse(float(moveX), float(moveY), s_settings.mouseSensitivity);
    }
  }

  void Configure(const Settings &settings)
  {
    if (!s_stopAtExit)
      atexit(Stop);
    s_stopAtExit = true;

    const bool mice = settings.source[0] == Mouse || settings.source[1] == Mouse;
    if (mice && !s_miceOn)
    {
      const Result rc = padPointerInitialize(&s_pointer, 1920, 1080);
      s_miceOn = R_SUCCEEDED(rc);
      if (R_FAILED(rc))
        fprintf(stderr, "Aim: could not start the Joy-Con mouse (0x%x)\n", rc);
    }
    else if (!mice && s_miceOn)
    {
      padPointerExit(&s_pointer);
      s_miceOn = false;
    }

    for (int i = 0; i < kPlayers; i++)
    {
      Player &p = s_players[i];
      const int source = settings.source[i];
      if (source != s_settings.source[i])
        p.aim.Center();             // a gyro is centered again when it answers
      if (source != Gyro)
        StopSensor(p);
      if (source != Mouse)
        ForgetMice(p);
    }
    // A zero point in the settings counts when it is new. One that was found
    // since then is better than the same old one.
    for (int i = 0; i < kSensors; i++)
    {
      if (ZeroText(settings.zero[i]) == ZeroText(s_settings.zero[i]) || ZeroText(settings.zero[i]) == ZeroText(s_zero[i]))
        continue;
      s_zero[i] = settings.zero[i];
      for (Player &p : s_players)
      {
        if (p.sensorOn && p.kind == i)
          ForgetShots(p);
      }
    }
    s_settings = settings;
    for (int i = 0; i < kPlayers; i++)
    {
      if (s_players[i].sensorOn && !s_players[i].calibrating)
        ChooseCorrection(i);
    }
  }

  void Stop()
  {
    for (Player &p : s_players)
    {
      StopSensor(p);
      ForgetMice(p);
    }
    if (s_miceOn)
      padPointerExit(&s_pointer);
    s_miceOn = false;
    s_settings.source[0] = s_settings.source[1] = Stick;
    s_calibration = Calibration::Off;
    s_notes.clear();
    s_noteCount = 0;
    s_remind = Remind::No;
  }

  void Update(bool hold)
  {
    for (int i = 0; i < kPlayers; i++)
    {
      if (s_settings.source[i] == Gyro)
        UpdateGyro(i);
      else if (s_settings.source[i] == Mouse)
        UpdateMouse(i, hold);
    }
    UpdateCalibration();
  }

  namespace
  {
    // target: the player points at the target, without seeing the aim. With a
    // button, in the middle of the game, it is only about the middle.
    void CenterNow(int player, bool target)
    {
      Player &p = s_players[player];
      if (s_settings.source[player] != Gyro || !p.gyroLive)
      {
        p.aim.Center();
        return;
      }
      const float height = p.aim.TipHeight();
      const bool elsewhere = LikeRemote(player) && std::fabs(height - s_zero[p.kind].level) > kHighestMiddle;
      Note("Aim: player %d centered %s after %.0f s: it was turned %.1f degrees to the %s and %.1f %s, its tip points %.0f up%s", player + 1,
           target ? "at the target" : "with a button", p.sinceCenter, std::fabs(p.aim.Turn()), p.aim.Turn() > 0.0f ? "left" : "right",
           std::fabs(p.aim.Tilt()), p.aim.Tilt() > 0.0f ? "up" : "down", height, elsewhere ? " (not at a screen: level is the middle)" : "");
      if (elsewhere)
      {
        CenterUnasked(p);
        return;
      }
      const AimMath::Aim::Far far = p.aim.TakeFar();
      Note("Aim: player %d: since then it was turned up to %.0f degrees to the left and %.0f to the right, and pointed up or down by up to %.0f", player + 1, far.left, far.right, far.steep);
      if (target)
        LearnFromShot(player);
      p.aim.Center();
      p.sinceCenter = 0.0;
      p.astray = p.lost = false;
      if (target && LikeRemote(player))
      {
        // For when it has to be centered without being pointed at the middle
        Zero &zero = s_zero[p.kind];
        zero.middle = zero.middleKnown ? 0.5f * (zero.middle + height) : height;
        zero.middleKnown = true;
        p.found |= zero.known;
      }
    }
  }

  void Center(int player) { CenterNow(player, false); }
  void Shot(int player) { CenterNow(player, true); }

  int Source(int player) { return s_settings.source[player]; }

  bool NeedsTarget(int player)
  {
    return s_settings.source[player] == Gyro && !InHandheld(player);
  }

  bool WantsCenter(int player)
  {
    const Player &p = s_players[player];
    return s_settings.source[player] == Gyro && p.sensorOn && p.gyroLive && (p.astray || p.sinceCenter > 3.0);
  }

  bool TakeLost()
  {
    bool any = false;
    for (int i = 0; i < kPlayers; i++)
    {
      any |= s_players[i].lost && s_settings.source[i] == Gyro && s_players[i].sensorOn;
      s_players[i].lost = false;
    }
    return any;
  }

  void Begin(int player, bool pressed)
  {
    Player &p = s_players[player];
    if (s_settings.source[player] != Gyro || !p.gyroLive)
    {
      p.aim.Center();
      return;
    }
    if (pressed)
    {
      Shot(player);
      return;
    }
    p.lost = false;
    Note("Aim: player %d: the game begins, it was turned %.1f degrees to the %s by then", player + 1, std::fabs(p.aim.Turn()), p.aim.Turn() > 0.0f ? "left" : "right");
    CenterUnasked(p);
  }

  bool LikeRemote(int player)
  {
    return s_players[player].sensorOn && IsJoyCon(s_players[player].kind);
  }

  const char *ZeroKey(int sensor)
  {
    static const char *const keys[kSensors] = { "GyroZeroHandheld", "GyroZeroPro", "GyroZeroLeft", "GyroZeroRight",
                                                "GyroZeroPro2", "GyroZeroLeft2", "GyroZeroRight2" };
    return keys[sensor];
  }

  std::string ZeroText(const Zero &zero)
  {
    if (!zero.known && zero.level == 0.0f)
      return "none";
    char text[96];
    snprintf(text, sizeof(text), "%.3f,%.3f,%.3f,%.1f,%s", zero.x, zero.y, zero.z, zero.level, !zero.known ? "system" : zero.raw ? "raw" : "rest");
    if (zero.hand != 0.0f || zero.middleKnown)
      snprintf(text + strlen(text), sizeof(text) - strlen(text), ",%.3f", zero.hand);
    if (zero.middleKnown)
      snprintf(text + strlen(text), sizeof(text) - strlen(text), ",%.1f", zero.middle);
    return text;
  }

  // "0.12,-0.30,0.05,7.2,raw": degrees per second, and how high the tip points
  // on a table. "rest": the system finds the zero point whenever the controller
  // lies still, and there is none of ours. Before 0.4.9 there was no word or
  // "own": measured on top of the system's correction, so only the height is of
  // use. After that, what was learned from the target: hand and middle.
  Zero ReadZero(const std::string &text)
  {
    Zero zero;
    char who[8] = "";
    const int parts = sscanf(text.c_str(), "%f,%f,%f,%f,%7[^,],%f,%f", &zero.x, &zero.y, &zero.z, &zero.level, who, &zero.hand, &zero.middle);
    if (parts < 4 || !(std::fabs(zero.level) < 20.0f))
      zero.level = 0.0f;
    const float most = AimMath::Rest::kMostZero;
    zero.known = parts >= 5 && (std::string(who) == "raw" || std::string(who) == "rest") && std::fabs(zero.x) < most && std::fabs(zero.y) < most && std::fabs(zero.z) < most;
    zero.raw = zero.known && std::string(who) == "raw";
    if (!zero.raw)
      zero.x = zero.y = zero.z = 0.0f;
    if (!zero.raw || parts < 6 || !(std::fabs(zero.hand) <= kMostHand))
      zero.hand = 0.0f;
    zero.middleKnown = parts == 7 && std::fabs(zero.middle) < 60.0f;
    if (!zero.middleKnown)
      zero.middle = 0.0f;
    return zero;
  }

  bool CanCalibrate()
  {
    for (int i = 0; i < kPlayers; i++)
    {
      if (s_settings.source[i] == Gyro && s_players[i].sensorOn && s_players[i].gyroLive)
        return true;
    }
    return false;
  }

  bool RemindToCalibrate()
  {
    if (s_remind != Remind::Now)
      return false;
    s_remind = Remind::Done;
    return true;
  }

  void StartCalibration()
  {
    for (int i = 0; i < kPlayers; i++)
    {
      Player &p = s_players[i];
      p.calibrating = s_settings.source[i] == Gyro && p.sensorOn && p.gyroLive;
      p.calibrated = false;
      p.rest.Reset();
      p.still = 0.0f;
      if (p.calibrating)
        SetOwnCorrection(i, true, true);
    }
    s_calibrationUpdates = 0;
    s_calibration = CanCalibrate() ? Calibration::Running : Calibration::Failed;
  }

  Calibration CalibrationState()
  {
    return s_calibration;
  }

  float CalibrationProgress(int player)
  {
    const Player &p = s_players[player];
    if (s_calibration == Calibration::Off || !p.calibrating)
      return -1.0f;
    if (p.calibrated)
      return 1.0f;
    // Whole parts, and the one that is being measured
    const float done = !p.lying ? std::min(p.still, kAsked.seconds) : kAsked.seconds + (p.raw ? p.parts + 0.5f * std::min(p.rest.Seconds(), 1.0f) : p.still - kAsked.seconds);
    return std::min(done / (kAsked.seconds + kAskedParts), 0.99f);
  }

  bool InHandheld(int player)
  {
    return s_players[player].sensorOn && s_players[player].kind == Handheld;
  }

  std::vector<std::pair<std::string, std::string>> EndCalibration()
  {
    std::vector<std::pair<std::string, std::string>> lines;
    for (int i = 0; i < kPlayers; i++)
    {
      Player &p = s_players[i];
      const bool was = p.calibrating;
      if (was && p.calibrated)
        lines.emplace_back(ZeroKey(p.kind), ZeroText(s_zero[p.kind]));
      p.calibrating = p.calibrated = false;
      p.rest.Reset();
      if (was && p.sensorOn)
        ChooseCorrection(i);          // back to what it was, if nothing was measured
    }
    s_calibration = Calibration::Off;
    return lines;
  }

  std::vector<std::pair<std::string, std::string>> TakeFound()
  {
    std::vector<std::pair<std::string, std::string>> lines;
    for (Player &p : s_players)
    {
      if (p.found && p.sensorOn)
        lines.emplace_back(ZeroKey(p.kind), ZeroText(s_zero[p.kind]));
      p.found = false;
    }
    return lines;
  }

  std::vector<std::string> TakeNotes()
  {
    std::vector<std::string> notes;
    notes.swap(s_notes);
    return notes;
  }

  std::string Describe(int player)
  {
    const Player &p = s_players[player];
    if (s_settings.source[player] != Gyro || !p.sensorOn)
      return "";
    char text[448];
    snprintf(text, sizeof(text), "Aim: player %d: %s, zero point %s, %.1f ms per reading, %llu of %llu missed, %llu exactly 0, corrected by %s, %.0f s since it was centered, tip %.0f degrees up, aims %.0f left and %.0f up",
             player + 1, kSensorNames[p.kind], ZeroText(s_zero[p.kind]).c_str(), p.readings ? p.readingTime * 1000.0 / double(p.readings) : 0.0,
             (unsigned long long)p.missed, (unsigned long long)(p.readings + p.missed), (unsigned long long)p.zeros,
             Corrector(p), p.sinceCenter, p.aim.TipHeight(), p.aim.Turn(), p.aim.Tilt());
    if (p.raw)
      snprintf(text + strlen(text), sizeof(text) - strlen(text), ", learned from %d shots (+-%.3f)%s", p.hand.Shots(), p.hand.Unsure(), p.aim.Lying() ? ", lies still" : "");
    int moves = 0;
    const float scale = p.aim.Scale(moves);
    if (moves)
      snprintf(text + strlen(text), sizeof(text) - strlen(text), ", the gyro says %.2f where gravity says 1 (%d times)", scale, moves);
    return text;
  }

  bool Get(int player, float &x, float &y)
  {
    const Player &p = s_players[player];
    const bool live = (s_settings.source[player] == Gyro && p.sensorOn && p.gyroLive) ||
                      (s_settings.source[player] == Mouse && s_miceOn && p.mouseLive);
    if (!live)
      return false;
    x = p.aim.X();
    y = p.aim.Y();
    return true;
  }

  void StickPosition(int player, float &x, float &y)
  {
    const SwitchPads::View &view = SwitchPads::Get(player);
    x = 0.5f + 0.5f * view.stickX;
    y = 0.5f - 0.5f * view.stickY;
  }

  bool MouseInUse(int player)
  {
    return s_settings.source[player] == Mouse && s_miceOn && s_players[player].mouseLive;
  }

  bool MouseButton(int player)
  {
    return MouseInUse(player) && s_players[player].mouseButton;
  }

  const char *Status(int player)
  {
    const Player &p = s_players[player];
    if (!SwitchPads::Get(player).connected)
      return "no controller";
    switch (s_settings.source[player])
    {
    case Gyro:
      return p.gyroLive ? "gyro working" : p.sensorOn ? "waiting for the gyro" : "this controller has no gyro";
    case Mouse:
      return p.mouseLive ? "mouse working" : s_miceOn ? "slide the Joy-Con on its edge" : "mouse not available";
    default:
      return "stick";
    }
  }
}

#endif // __SWITCH2__
