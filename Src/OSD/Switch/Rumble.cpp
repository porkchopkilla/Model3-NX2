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
 **
 ** Supermodel is distributed in the hope that it will be useful, but WITHOUT
 ** ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 ** FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License for
 ** more details.
 **
 ** You should have received a copy of the GNU General Public License along
 ** with Supermodel.  If not, see <http://www.gnu.org/licenses/>.
 **/

/*
 * Rumble.cpp
 *
 * See Rumble.h.
 */

#ifdef __SWITCH2__

#include <switch.h>

#include "Rumble.h"
#include "SwitchPads.h"
#include "SwitchLog.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

namespace Rumble
{
  namespace
  {
    // As in Inputs/Input.h (EForceFeedback), and a byte for a board
    enum Kind { KindStop = -1, KindForce = 0, KindVibrate = 3, KindByte = 100 };
    struct Order { int kind; float value; };

    std::mutex s_lock;
    std::vector<Order> s_orders;                      // under s_lock
    std::atomic_bool s_active { false };
    std::atomic_bool s_wantsBoard { false };

    CWheelFeel s_feel;
    std::chrono::steady_clock::time_point s_last;

    // The controller
    u32 s_id = 0, s_style = 0;
    HidVibrationDeviceHandle s_handles[2];
    bool s_right[2] = { false, true };
    bool s_motor[2] = { false, false };               // a GameCube controller: only on and off
    int  s_count = 0;
    bool s_shaking = false;
    bool s_failed = false;

    // For the log
    unsigned s_bytes[256] = {}, s_forces = 0, s_vibrations = 0, s_total = 0, s_frames = 0, s_felt = 0, s_clear = 0;
    unsigned s_rough[6] = {};                         // frames: none, up to 0.2, 0.4, 0.7, 1, and more

    void Send(const CWheelFeel::Feel &feel)
    {
      if (!s_count)
        return;
      HidVibrationValue values[2];
      for (int i = 0; i < s_count; i++)
      {
        CWheelFeel::Side side = s_right[i] ? feel.right : feel.left;
        if (s_count == 1)
          side = feel.left.low > feel.right.low ? feel.left : feel.right;
        values[i].amp_low = side.low;
        values[i].freq_low = side.lowHz;
        values[i].amp_high = side.high;
        values[i].freq_high = side.highHz;
        if (s_motor[i])
          hidSendVibrationGcErmCommand(s_handles[i], side.low > 0.25f ? HidVibrationGcErmCommand_Start : HidVibrationGcErmCommand_Stop);
      }
      if (s_motor[0])
        return;
      // One Joy-Con of a pair that two players share
      if (s_count == 2 && SwitchPads::IsSplit())
      {
        const bool right = SwitchPads::Get(0).hold != PadLayout::LeftAlone;
        const HidVibrationValue none = { 0.0f, 160.0f, 0.0f, 320.0f };
        const HidVibrationValue own = feel.left.low > feel.right.low ? values[s_right[0] ? 1 : 0] : values[s_right[0] ? 0 : 1];
        for (int i = 0; i < 2; i++)
          values[i] = s_right[i] == right ? own : none;
      }
      const Result rc = hidSendVibrationValues(s_handles, values, s_count);
      if (R_FAILED(rc) && !s_failed)
      {
        s_failed = true;
        SwitchLog("Rumble: the controller does not take it (%08X).", unsigned(rc));
      }
    }

    void Quiet()
    {
      if (s_shaking)
        Send(CWheelFeel::Feel());
      s_shaking = false;
    }

    // Which controller player 1 has now
    void FindController()
    {
      u32 id = HidNpadIdType_No1;
      u32 set = hidGetNpadStyleSet(HidNpadIdType_No1);
      if (!set)
      {
        id = HidNpadIdType_Handheld;
        set = hidGetNpadStyleSet(HidNpadIdType_Handheld);
      }
      const u32 style = set & (0u - set);             // one of them
      if (id == s_id && style == s_style)
        return;
      Quiet();
      s_id = id;
      s_style = style;
      s_count = 0;
      s_failed = false;
      if (!style)
        return;
      const bool two = style == HidNpadStyleTag_NpadFullKey || style == HidNpadStyleTag_NpadHandheld || style == HidNpadStyleTag_NpadJoyDual;
      const int count = two ? 2 : 1;
      const Result rc = hidInitializeVibrationDevices(s_handles, count, HidNpadIdType(id), HidNpadStyleTag(style));
      if (R_FAILED(rc))
      {
        SwitchLog("Rumble: none with this controller (style %X, %08X).", unsigned(style), unsigned(rc));
        return;
      }
      s_count = count;
      for (int i = 0; i < count; i++)
      {
        HidVibrationDeviceInfo info = {};
        const Result known = hidGetVibrationDeviceInfo(s_handles[i], &info);
        s_right[i] = R_SUCCEEDED(known) && info.position ? info.position == HidVibrationDevicePosition_Right : i == 1;
        s_motor[i] = R_SUCCEEDED(known) && info.type == HidVibrationDeviceType_GcErm;
        SwitchLog("Rumble: controller %u, style %X, part %d: kind %u, position %u (%08X)", unsigned(id), unsigned(style), i, unsigned(info.type), unsigned(info.position), unsigned(known));
      }
    }
  }

  void Start(CWheelFeel::Board board)
  {
    std::lock_guard<std::mutex> lock(s_lock);
    s_orders.clear();
    s_feel.Start(board);
    s_last = std::chrono::steady_clock::now();
    std::memset(s_bytes, 0, sizeof(s_bytes));
    s_forces = s_vibrations = s_total = s_frames = s_felt = s_clear = 0;
    std::memset(s_rough, 0, sizeof(s_rough));
    s_id = s_style = 0;
    s_count = 0;
    s_shaking = false;
    s_active = board != CWheelFeel::Board::None;
    if (s_active)
    {
      bool permitted = true;
      hidIsVibrationPermitted(&permitted);
      if (!permitted)
        SwitchLog("Rumble: controller vibration is switched off in the console's own settings.");
    }
  }

  void Command(uint8_t data)
  {
    if (!s_active)
      return;
    std::lock_guard<std::mutex> lock(s_lock);
    if (s_orders.size() < 256)
      s_orders.push_back({ KindByte, float(data) });
  }

  void Force(int kind, float value)
  {
    if (!s_active)
      return;
    std::lock_guard<std::mutex> lock(s_lock);
    if (s_orders.size() < 256)
      s_orders.push_back({ kind, value });
  }

  bool WantsWheelBoard()                 { return s_wantsBoard; }
  void SetWantsWheelBoard(bool wanted)   { s_wantsBoard = wanted; }

  void Update(int strength, bool playing, float wheel)
  {
    if (!s_active)
      return;
    static std::vector<Order> orders;
    orders.clear();
    {
      std::lock_guard<std::mutex> lock(s_lock);
      orders.swap(s_orders);
    }
    for (const Order &order : orders)
    {
      switch (order.kind)
      {
      case KindByte:
        s_feel.Command(uint8_t(order.value));
        s_bytes[uint8_t(order.value)]++;
        break;
      case KindStop:            s_feel.Stop(); break;
      case KindForce:   s_feel.Force(order.value); s_forces++; break;
      case KindVibrate:         s_feel.Vibrate(order.value); s_vibrations++; break;
      default:                break;                  // what centers or holds the wheel
      }
      s_total++;
    }

    const auto now = std::chrono::steady_clock::now();
    const float seconds = std::chrono::duration<float>(now - s_last).count();
    s_last = now;
    CWheelFeel::Feel feel = s_feel.Step(seconds, wheel);
    s_frames++;
    const float rough = s_feel.Rough();
    s_rough[rough <= 0.0f ? 0 : rough <= 0.2f ? 1 : rough <= 0.4f ? 2 : rough <= 0.7f ? 3 : rough <= 1.0f ? 4 : 5]++;
    // (More than a trace, whatever the setting)
    s_clear += std::max(feel.left.low, feel.right.low) > 0.3f;
    if (!playing || strength <= Off)
    {
      Quiet();
      return;
    }

    FindController();
    static const float gains[] = { 0.0f, 0.35f, 0.65f, 1.0f };
    const float gain = gains[std::min(strength, int(Strong))];
    for (CWheelFeel::Side *side : { &feel.left, &feel.right })
    {
      side->low *= gain;
      side->high *= gain;
    }
    if (feel.Any())
    {
      Send(feel);
      s_shaking = true;
      s_felt++;
    }
    else
      Quiet();
  }

  void Stop()
  {
    if (!s_active)
      return;
    Quiet();
    s_active = false;
    if (s_feel.GetBoard() == CWheelFeel::Board::Forces)
      SwitchLog("Rumble: %u orders from the wheel's board (%u forces, %u vibrations), felt in %u of %u frames, clearly in %u", s_total, s_forces, s_vibrations, s_felt, s_frames, s_clear);
    else
    {
      // The most frequent ones, to see how a game uses its wheel
      std::string text;
      for (int k = 0; k < 32; k++)
      {
        unsigned *const most = std::max_element(s_bytes, s_bytes + 256);
        if (!*most)
          break;
        char part[32];
        snprintf(part, sizeof(part), "%s%02X %u", k ? ", " : "", unsigned(most - s_bytes), *most);
        text += part;
        *most = 0;
      }
      SwitchLog("Rumble: %u orders for the wheel (%s), felt in %u of %u frames, clearly in %u", s_total, text.empty() ? "none" : text.c_str(), s_felt, s_frames, s_clear);
    }
    if (s_feel.GetBoard() == CWheelFeel::Board::Forces || s_feel.GetBoard() == CWheelFeel::Board::Rally)
      SwitchLog("Rumble: how rough the road was, in frames: not at all %u, up to 0.2: %u, 0.4: %u, 0.7: %u, 1.0: %u, more: %u",
                s_rough[0], s_rough[1], s_rough[2], s_rough[3], s_rough[4], s_rough[5]);
  }
}

#endif // __SWITCH2__
