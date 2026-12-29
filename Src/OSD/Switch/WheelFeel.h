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
 * WheelFeel.h
 *
 * Model3NX2 (December 2026): what the motor in a racing cabinet's steering wheel does, as something to
 * feel in a controller. No console headers, so it can be tried on a PC.
 *
 * A wheel is pushed, a controller can only shake. So this keeps the jolts and
 * the shaking, and leaves out what holds or centers a wheel: played as a
 * vibration, that would be there all the time.
 *
 * The same goes for a road that is rough for long. In the rally games the
 * wheel trembles all the way over dirt. It is heavy, so the driver feels
 * little of that, but a controller turns every nudge into a buzz. So what goes
 * on and on fades to a trace after a moment, and what stands out from it is
 * felt as before: bumps, landings, crashes, and the change from tarmac to dirt.
 *
 * Three kinds of boards turn the wheels of the Model 2 games. The game sends
 * one byte, which stays in effect until the next:
 *
 *   Daytona USA (EPR-16488A)
 *     0x      motor on (05-07, 0A, 0D-0F) or off
 *     1x      nothing         2x  heavy wheel       3x  centering
 *     40-47   away from the center: the car is on the grass
 *     50-57, 60-67  a push to one side: contact, 7 a crash
 *   INDY 500, Touring Car, Over Rev, Super GT 24h (EPR-18261)
 *     as above, but a push of 0 is none, and
 *     Ax, Bx  shaking: half its period in 32 ms, its strength (0-7)
 *     1x, 01, 08-0F  stop, the shaking too
 *   Sega Rally Championship (EPR-17891)
 *     80-9F, C0-DF  turn right or left with this force, worked out by the game
 *             for every frame from the car and the road
 *     40-5F   brake           00  nothing
 *
 * Known from the programs of those boards, by the work of the authors of
 * sm2-emu / Keisho (dmanlfc, njz3; GPL 3 or later), m2-hle2 (biggestsonicfan)
 * and daytona-arcade-recomp (alphanu1). The code here is new.
 *
 * The boards of the Model 3 games run their own programs (WheelBoard.cpp),
 * which give a force and a vibration.
 */

#ifndef INCLUDED_WHEELFEEL_H
#define INCLUDED_WHEELFEEL_H

#include <algorithm>
#include <cmath>
#include <cstdint>

class CWheelFeel
{
public:
  enum class Board { None, Daytona, Indy, Rally, Forces };      // Forces: Model 3

  // For one side of the controller: two vibrations, strength 0 to 1 and Hz
  struct Side { float low = 0.0f, lowHz = 160.0f, high = 0.0f, highHz = 320.0f; };
  struct Feel
  {
    Side left, right;
    bool Any() const { return left.low > 0.0f || left.high > 0.0f || right.low > 0.0f || right.high > 0.0f; }
  };

  void Start(Board board)
  {
    *this = CWheelFeel();
    m_board = board;
  }

  Board GetBoard() const { return m_board; }

  // Model 2: a byte for the drive board
  void Command(uint8_t c)
  {
    const int n = c & 7;
    switch (m_board)
    {
    case Board::Daytona:
      if (c < 0x10)
      {
        m_on = c == 0x0a || n >= 5;
        if (!m_on)
          Stop();
      }
      else if (c < 0x70)
      {
        Nothing();
        if (c & 8)
          break;                                // no effect on this board
        if ((c >> 4) == 4)
          Shake(0.40f + 0.06f * n, 0.6f);
        else if ((c >> 4) == 5 || (c >> 4) == 6)
          Jolt(0.35f + 0.65f * n / 7.0f);
      }
      break;                                    // 70 and up: settings, questions

    case Board::Indy:
      if (c == 0x01 || (c >= 0x08 && c < 0x20))
      {
        Stop();
      }
      else if (c >= 0x20 && c < 0x70)
      {
        if ((c >> 4) == 4)
          Shake(0.40f + 0.06f * n, 0.6f);
        else if ((c >> 4) == 5 || (c >> 4) == 6)
        {
          // One that dies away is sent as a row of smaller ones
          if (n == 0)
            Nothing();
          else
            Jolt(n / 7.0f);
        }
        else
          Nothing();
      }
      else if ((c >> 4) == 0xa)
        m_period = n;
      else if ((c >> 4) == 0xb)
        m_amplitude = n;
      break;

    case Board::Rally:
      if ((c & 0xa0) == 0x80)
        m_torque = float((c & 0x1f) + 1) / ((c & 0x40) ? -32.0f : 32.0f);
      else if (c == 0x00 || (c & 0xe0) == 0x40)
        m_torque = 0.0f;
      break;

    default:
      break;
    }
  }

  // Model 3: right is positive
  void Force(float torque)   { m_torque = std::clamp(torque, -1.0f, 1.0f); }
  void Vibrate(float strength)
  {
    if (strength <= 0.0f)
      m_shake = 0.0f;
    else
      Shake(std::clamp(strength, 0.0f, 1.0f), 3.0f);
  }
  void Stop()                { Nothing(); m_jolt = 0.0f; m_torque = 0.0f; m_period = m_amplitude = 0; }

  // How rough the road is, by what it does to the wheel, for the log
  float Rough() const        { return m_rough; }

  // Once per frame. wheel: where the player steers, -1 to 1
  Feel Step(float seconds, float wheel)
  {
    seconds = std::clamp(seconds, 0.001f, 0.1f);
    m_time += seconds;

    // A jolt: strong for a moment, then hardly there, however long the push
    float jolt = 0.0f;
    if (m_jolt > 0.0f)
    {
      m_joltTime += seconds;
      const float fade = std::clamp((m_joltTime - 0.12f) / (m_joltOver ? 0.1f : 0.35f), 0.0f, 1.0f);
      jolt = m_jolt * (1.0f - (m_joltOver ? 1.0f : 0.95f) * fade);
      if (jolt <= 0.0f || m_joltTime > 1.5f)
        m_jolt = jolt = 0.0f;
    }

    // A force that is there all the time is mostly the centering. What the
    // road does to it are its quick changes. Steering changes it too, so the
    // faster the player steers, the less of it counts.
    const float steered = std::fabs(wheel - m_wheel);
    m_wheel = wheel;
    m_steering = std::max(steered, m_steering * std::exp(-seconds / 0.06f));
    m_slow += (m_torque - m_slow) * (1.0f - std::exp(-seconds / 0.035f));
    const float quick = std::max(0.0f, std::fabs(m_torque - m_slow) - 0.07f - 0.7f * m_steering);
    m_rough = std::max(quick * 2.2f, m_rough * std::exp(-seconds / 0.05f));
    if (m_rough < 0.02f)
      m_rough = 0.0f;
    // How rough it has been lately: it takes a moment to get used to, and
    // longer to forget. Of that a trace is left; all of what is well above it.
    const float above = std::clamp((m_rough - 1.2f * m_usual) / (0.6f * m_usual + 0.1f), 0.0f, 1.0f);
    m_usual += (m_rough - m_usual) * (1.0f - std::exp(-seconds / (m_rough > m_usual ? 0.5f : 1.5f)));
    constexpr float kTrace = 0.15f;
    m_road = std::min(1.0f, m_rough) * (kTrace + (1.0f - kTrace) * above * above * (3.0f - 2.0f * above));
    if (m_road < 0.03f)
      m_road = 0.0f;
    const float road = std::max(jolt, m_road);

    // Shaking
    float shake = 0.0f;
    if (m_shake > 0.0f)
    {
      m_shakeTime += seconds;
      shake = m_shake * (1.0f - std::clamp((m_shakeTime - m_shakeLimit) / 0.3f, 0.0f, 1.0f));
      // Bumps, about 14 a second, no two the same
      const float wave = std::sin(m_time * 88.0f) + 0.6f * std::sin(m_time * 53.0f + 1.0f);
      shake *= 0.45f + 0.35f * std::fabs(wave);
    }
    if (m_period && m_amplitude)
    {
      const float half = 0.032f * m_period;
      const bool on = std::fmod(m_time, 2.0f * half) < half;
      shake = std::max(shake, m_amplitude / 7.0f * (on ? 1.0f : 0.15f));
    }

    Feel feel;
    if (!m_on)
      return feel;
    Side side;
    const float strongest = std::max(road, shake);
    if (strongest <= 0.01f)
      return feel;
    // A blow is felt deeper than bumps
    side.low = Curve(strongest);
    side.lowHz = road >= shake ? 150.0f - 50.0f * road : 110.0f + 30.0f * std::sin(m_time * 31.0f);
    side.high = Curve(road >= shake ? 0.55f * road : 0.35f * shake);
    side.highHz = road >= shake ? 260.0f : 210.0f;
    feel.left = feel.right = side;
    // Where the game says to which side the wheel is pulled
    if ((m_board == Board::Rally || m_board == Board::Forces) && road > shake && jolt <= m_road)
    {
      Side &other = m_torque - m_slow > 0.0f ? feel.left : feel.right;
      other.low *= 0.6f;
      other.high *= 0.6f;
    }
    return feel;
  }

private:
  Board m_board = Board::None;
  bool  m_on = true;
  float m_time = 0.0f;
  float m_jolt = 0.0f, m_joltTime = 0.0f;
  bool  m_joltOver = false;
  float m_shake = 0.0f, m_shakeTime = 0.0f, m_shakeLimit = 0.0f;
  int   m_period = 0, m_amplitude = 0;
  float m_torque = 0.0f, m_slow = 0.0f, m_road = 0.0f;
  float m_rough = 0.0f, m_usual = 0.0f;
  float m_wheel = 0.0f, m_steering = 0.0f;

  static float Curve(float x) { return x <= 0.0f ? 0.0f : std::pow(std::min(x, 1.0f), 0.75f); }

  // (A jolt may be there for one frame only. It is still felt.)
  void Nothing() { m_shake = 0.0f; m_joltOver = true; }

  void Jolt(float strength)
  {
    m_shake = 0.0f;
    m_jolt = strength;
    m_joltTime = 0.0f;
    m_joltOver = false;
  }

  // limit: if nothing else comes in so many seconds, it fades
  void Shake(float strength, float limit)
  {
    m_jolt = 0.0f;
    m_shake = strength;
    m_shakeTime = 0.0f;
    m_shakeLimit = limit;
  }
};

#endif // INCLUDED_WHEELFEEL_H
