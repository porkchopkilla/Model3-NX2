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
 * AimMath.h
 *
 * Model3NX2 (December 2026): turns gyro and mouse movement into a point on the
 * game's screen. No console headers, so it can be tested on a PC.
 *
 * The point is a fraction of the 4:3 game picture: (0,0) top left, (1,1)
 * bottom right.
 *
 * Controller axes: x to the right, y towards the top edge (the shoulder
 * buttons), z out of the face. Acceleration is the direction of gravity (0,0,-1
 * lying on a table), angular velocity is in turns per second, anticlockwise
 * around each axis.
 */

#ifndef INCLUDED_AIMMATH_H
#define INCLUDED_AIMMATH_H

#include <algorithm>
#include <cmath>

namespace AimMath
{
  struct Vec3
  {
    float x, y, z;
  };

  inline float Dot(const Vec3 &a, const Vec3 &b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
  inline Vec3 Cross(const Vec3 &a, const Vec3 &b)
  {
    return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
  }
  inline float Length(const Vec3 &a) { return std::sqrt(Dot(a, a)); }

  inline Vec3 Scaled(const Vec3 &a, float f) { return { a.x * f, a.y * f, a.z * f }; }
  inline Vec3 Sum(const Vec3 &a, const Vec3 &b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
  inline Vec3 Minus(const Vec3 &a, const Vec3 &b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
  inline Vec3 Unit(const Vec3 &a)
  {
    const float l = Length(a);
    return l > 1e-6f ? Scaled(a, 1.0f / l) : Vec3{ 0.0f, 0.0f, 1.0f };
  }

  constexpr float kRadians = 6.2831853f;      // per turn
  constexpr float kDegrees = 57.2957795f;     // per radian

  // Turning the controller by this many degrees crosses the whole picture at
  // 100% sensitivity. 40:30 keeps the picture's 4:3, so a slanted movement
  // stays slanted by the same angle.
  constexpr float kDegreesAcross = 40.0f;
  constexpr float kDegreesDown = 30.0f;

  // Mouse counts for the same, in a pointer area 1920 wide.
  constexpr float kMouseAcross = 1920.0f;
  constexpr float kMouseDown = 1440.0f;

  // However far a controller is turned past an edge, coming back lands where
  // the player expects. (Until 0.8.1 what went further than 45 degrees past an
  // edge was forgotten, and the middle was somewhere else afterwards.) Only
  // without a measured zero point, when the aim wanders off to one side, there
  // is a limit: pushing against an edge brings it back.
  constexpr float kBeyondUnknown = 60.0f;
  // Pointing this steeply up or down, there is no telling left from right. The
  // aim keeps to the side it was on, and is right again when the tip comes back.
  constexpr float kSteep = 78.0f;

  // Without a measured zero point: slower than this (degrees per second, on
  // average over a moment) the hand is meant to be still. The slower, the less
  // of it counts, so that what is left does not move the aim on its own. With
  // one, every movement counts in full, however slow: what is dropped in one
  // direction and not in the other adds up.
  constexpr float kStill = 0.6f;
  constexpr float kMoment = 0.15f;            // seconds

  // Lying on a table, and in nobody's hand: as even as only that is, for a
  // second. The aim stands still then.
  constexpr float kLyingGyro = 0.55f;         // degrees per second, the most uneven axis
  constexpr float kLyingAccel = 0.0035f;      // g
  constexpr float kLyingTurn = 0.30f;         // degrees per second, on average
  constexpr float kLyingMoment = 0.25f, kLyingSeconds = 1.0f;

  /*
   * In the hand a gyro reports a little more or less than on a table: it gets
   * warm, and it is held at another angle. That is a few hundredths of a degree
   * per second, always to the same side, and nearly all of the drift: 2 to 5
   * degrees a minute. It cannot be seen in how the aim moves, because the player
   * follows the aim on the screen and makes up for it without noticing.
   *
   * It shows when the player points at the middle without seeing the aim: at the
   * target. How far the gyro says it has turned from one shot to another is that
   * error times the time between them. A player does not point exactly, though,
   * by two or three degrees. For one minute that would be as large as the error
   * itself. So this looks at all the shots together, from the first one on (a
   * Kalman filter with two unknowns: where the middle is in the gyro's own
   * terms, and how fast that moves). Pointing errors do not add up, the drift
   * does: the longer the game, the more exact it gets, and a bad shot is put
   * right by the next one.
   */
  class HandError
  {
  public:
    static constexpr float kPointing = 3.5f;          // degrees: how exactly a player points
    static constexpr float kNew = 0.15f;              // degrees per second: how large it can be, 0.28 has been seen...
    static constexpr float kKnown = 0.07f;            // ...and how much it changes from one day to another
    static constexpr float kMost = 0.50f;             // it is never larger
    static constexpr float kSway = 0.12f;             // degrees in a second's square root: sitting, one moves about
    static constexpr float kChange = 0.0012f;         // the same for the error itself, degrees per second

    // error: from an earlier game, if known
    void Reset(float error, bool known)
    {
      m_started = false;
      m_error = std::clamp(error, -kMost, kMost);
      m_errorVar = double(known ? kKnown : kNew) * (known ? kKnown : kNew);
      m_shots = 0;
    }

    // The controller has been in the hand for this long
    void Pass(double seconds)
    {
      m_errorVar += double(kChange) * kChange * seconds;
      if (!m_started)
        return;
      m_middle += m_error * seconds;
      m_middleVar += 2.0 * seconds * m_both + seconds * seconds * m_errorVar + double(kSway) * kSway * seconds;
      m_both += seconds * m_errorVar;
    }

    // Readings are missing, or the player sits elsewhere: the next shot begins anew
    void Lost() { m_started = false; }

    // The zero point it is added to has changed by itself
    void Shift(float by)
    {
      m_error = std::clamp(m_error + by, double(-kMost), double(kMost));
      m_errorVar += 0.02 * 0.02;
    }

    // Pointing at the target. turned: all the way the gyro says it has turned
    // since it was switched on, with nothing of this taken off. Returns false if
    // it tells nothing: the first shot, or the player has moved.
    bool Shot(double turned)
    {
      constexpr double unsure = double(kPointing) * kPointing;
      // A controller that was turned around once in between points there again
      const double off = std::remainder(turned - m_middle, 360.0), spread = m_middleVar + unsure;
      m_off = m_started ? float(off) : 0.0f;
      if (!m_started || off * off > 6.25 * spread)
      {
        m_started = true;
        m_middle = turned;
        m_middleVar = unsure;
        m_both = 0.0;
        return false;
      }
      m_middle = turned - off;
      const double byMiddle = m_middleVar / spread, byError = m_both / spread;
      m_middle += byMiddle * off;
      m_error = std::clamp(m_error + byError * off, double(-kMost), double(kMost));
      m_errorVar = std::max(m_errorVar - byError * m_both, 1e-7);
      m_both -= byMiddle * m_both;
      m_middleVar -= byMiddle * m_middleVar;
      m_shots++;
      return true;
    }

    float Error() const { return float(m_error); }              // degrees per second, to the left
    float Unsure() const { return float(std::sqrt(m_errorVar)); }
    float Off() const { return m_off; }                         // the last shot, from where it was expected
    int Shots() const { return m_shots; }

  private:
    bool m_started = false;
    double m_middle = 0.0, m_error = 0.0;
    double m_middleVar = 0.0, m_errorVar = double(kNew) * kNew, m_both = 0.0;
    float m_off = 0.0f;
    int m_shots = 0;
  };

  // Finds out whether the controller lies still, and what the gyro reports
  // then: its zero point, which is never quite 0 and changes as it warms up.
  class Rest
  {
  public:
    // How even the readings must be: degrees per second, and g
    struct Limits { float gyro, accel, seconds; };

    void Reset()
    {
      m_count = 0;
      m_seconds = 0.0f;
    }

    // One motion sample, in turns per second and g. True when the controller
    // has been still for limits.seconds: Zero() is what the gyro said, and the
    // next stretch of time begins.
    bool Add(const Vec3 &gyro, const Vec3 &accel, float seconds, const Limits &limits)
    {
      const float v[6] = { gyro.x * 360.0f, gyro.y * 360.0f, gyro.z * 360.0f, accel.x, accel.y, accel.z };
      if (m_count == 0)
      {
        for (int i = 0; i < 6; i++)
          m_mean[i] = m_spread[i] = 0.0;
      }
      m_count++;
      m_seconds += seconds;
      bool even = true;
      for (int i = 0; i < 6; i++)
      {
        const double d = v[i] - m_mean[i];
        m_mean[i] += d / m_count;
        m_spread[i] += d * (v[i] - m_mean[i]);
        const float limit = i < 3 ? limits.gyro : limits.accel;
        // One jolt ends it at once, the spread is for slow and small movement
        even &= std::fabs(d) < limit * 6.0f || m_count < 5;
        even &= m_spread[i] <= double(limit) * limit * std::max(m_count, 20);
        even &= i >= 3 || std::fabs(m_mean[i]) < kMostZero;
      }
      if (!even)
      {
        Reset();
        return false;
      }
      if (m_seconds < limits.seconds)
        return false;
      Finish();
      return true;
    }

    // Takes what there is so far for the result
    void Finish()
    {
      m_zero = { float(m_mean[0] / 360.0), float(m_mean[1] / 360.0), float(m_mean[2] / 360.0) };
      m_accel = { float(m_mean[3]), float(m_mean[4]), float(m_mean[5]) };
      m_noise = float(std::sqrt(std::max({ m_spread[0], m_spread[1], m_spread[2] }) / std::max(m_count, 1)));
      m_shake = float(std::sqrt(std::max({ m_spread[3], m_spread[4], m_spread[5] }) / std::max(m_count, 1)));
      Reset();
    }

    float Seconds() const { return m_seconds; }
    const Vec3 &Zero() const { return m_zero; }
    const Vec3 &Accel() const { return m_accel; }     // on average, in g
    float Noise() const { return m_noise; }           // degrees per second, the worst axis
    float Shake() const { return m_shake; }           // the same of the acceleration, in g

    // More than this (degrees per second) is a turning controller
    static constexpr float kMostZero = 8.0f;

  private:
    int m_count = 0;
    float m_seconds = 0.0f;
    double m_mean[6] = {}, m_spread[6] = {};
    Vec3 m_zero = { 0.0f, 0.0f, 0.0f };
    Vec3 m_accel = { 0.0f, 0.0f, 0.0f };
    float m_noise = 0.0f, m_shake = 0.0f;
  };

  // How high the tip of a controller points, in degrees: 0 when it lies flat.
  // From the acceleration of a controller that is not being moved.
  inline float TipHeight(const Vec3 &accel)
  {
    return std::asin(std::clamp(-accel.y / std::max(Length(accel), 0.01f), -1.0f, 1.0f)) * kDegrees;
  }

  // Follows the direction the controller points in, as a gun has one: how far
  // it is turned from where it was centred, and how high it points. Twisting
  // the controller around that direction changes neither.
  class Aim
  {
  public:
    // The way it is held now is the middle
    void Center()
    {
      Middle(m_haveUp ? Unit(Cross(m_up, RightAxis())) : m_barrel, m_haveUp);
      m_shownTilt = 0.0f;
    }

    // The direction it is turned to now is the middle, but its height is that
    // of a controller whose tip points `height` degrees up, however it is held
    // at the moment. 0: lying flat. That is how a Wii Remote feels.
    void CenterAtHeight(float height)
    {
      Middle({ 0.0f, std::cos(height / kDegrees), -std::sin(height / kDegrees) }, true);
      m_shownTilt = Tilt();
    }

    // How high the tip points, in degrees
    float TipHeight() const { return m_haveUp ? std::asin(std::clamp(m_up.y, -1.0f, 1.0f)) * kDegrees : 0.0f; }

    // Forget the direction of gravity (a new controller)
    void ResetGravity()
    {
      m_calm = 0.0f;
      m_haveCalm = false;
      m_haveUp = false;
      m_haveBarrel = false;
      m_settling = 0.0f;
      m_lean = { 0.0f, 0.0f, 0.0f };
    }

    // What the gyro reports when the controller lies still, in turns per
    // second. known: it was measured, and is not just a guess. hand: how much
    // more it reports in a hand than on a table, around the vertical, in
    // degrees per second.
    void SetZero(const Vec3 &zero, bool known, float hand = 0.0f)
    {
      m_zero = zero;
      m_zeroKnown = known;
      m_lean = { 0.0f, 0.0f, 0.0f };
      m_moment = { 0.0f, 0.0f, 0.0f };
      m_hand = hand;
    }
    void SetHand(float hand) { m_hand = hand; }

    // Which way it is turned, in degrees to the left of where it began, with
    // nothing taken off but the zero point; whole turns do not count. And for how
    // long it was not just lying there.
    double Turned() const { return m_haveBarrel ? Heading(m_barrel) - m_still : 0.0; }
    double InHand() const { return m_inHand; }
    bool Lying() const { return m_quiet >= kLyingSeconds; }

    float X() const { return std::clamp(m_x, 0.0f, 1.0f); }
    float Y() const { return std::clamp(m_y, 0.0f, 1.0f); }

    // How far it was turned to the left, to the right, and how steeply it
    // pointed up or down since this was asked last. For the log.
    struct Far { float left = 0.0f, right = 0.0f, steep = 0.0f; };
    Far TakeFar()
    {
      const Far far = m_far;
      m_far = Far();
      return far;
    }

    // Degrees from the centre: to the left, and up
    float Turn() const { return m_turn; }
    float Tilt() const { return m_haveBarrel ? std::asin(std::clamp(Dot(m_barrel, m_up), -1.0f, 1.0f)) * kDegrees : 0.0f; }

    // One motion sample. sensitivity 1 = 100%.
    void Gyro(const Vec3 &reported, const Vec3 &accel, float seconds, float sensitivity, bool invertX, bool invertY)
    {
      const Vec3 rate = Scaled(Minus(reported, m_zero), kRadians);    // radians per second
      const Vec3 change = Minus(Scaled(rate, kDegrees), m_moment);
      // A quick movement ends the moment, or it would be felt for a second
      m_moment = Sum(m_moment, Scaled(change, seconds / (seconds + (Length(change) > 4.0f ? 0.01f : kMoment))));
      const bool hadUp = m_haveUp && m_haveBarrel;
      const double before = hadUp ? Heading(m_barrel) : 0.0;
      // What gravity says about the zero point is good for the vertical, and
      // would only disturb the turning around it
      const Vec3 lean = Scaled(Minus(m_lean, Scaled(m_up, Dot(m_lean, m_up))), kRadians);
      UpdateUp(Minus(rate, lean), accel, seconds);
      Compare(Minus(rate, Scaled(m_lean, kRadians)), accel, seconds);
      if (!m_haveUp)
        return;
      if (!m_haveBarrel)
        Center();
      else if (m_middleOpen)
        Middle(m_barrel, true);

      const float height = Tilt();
      const bool steep = std::fabs(height) > kSteep;
      const double turned = steep || !hadUp ? 0.0 : std::remainder(Heading(m_barrel) - before, 360.0);
      // On average over a moment, so that a trembling hand is still, too
      if (!m_zeroKnown)
      {
        const float h = Dot(m_barrel, m_up);
        const float slow = (Dot(m_moment, m_up) - h * Dot(m_moment, m_barrel)) / std::max(1.0f - h * h, 0.1f);
        m_still += turned * (1.0 - std::min(std::fabs(slow) / kStill, 1.0f));
      }
      else if (LiesStill(rate, accel, seconds))
        m_still += turned;
      else
      {
        m_inHand += seconds;
        m_taken += double(m_hand) * seconds;
      }

      // Where it points follows from how it is held, not from adding up how
      // fast it turned to the side: so nothing gets lost far away from the
      // screen, or while it points at the floor
      if (!steep)
      {
        m_turn = float(std::remainder(Heading(m_barrel) - m_still - m_taken - m_middle, 360.0));
        const float limit = std::min(kDegreesAcross * 0.5f / std::max(sensitivity, 0.01f) + kBeyondUnknown, 170.0f);
        if (!m_zeroKnown && std::fabs(m_turn) > limit)
        {
          const float most = m_turn > 0.0f ? limit : -limit;
          m_middle += m_turn - most;
          m_turn = most;
        }
        m_far.left = std::max(m_far.left, m_turn);
        m_far.right = std::max(m_far.right, -m_turn);
      }
      m_far.steep = std::max(m_far.steep, std::fabs(height));

      // Hand tremor is smoothed only in what is shown, and only while the
      // controller hardly moves, so nothing gets lost and nothing lags
      const float tilt = Tilt();
      const float speed = Length(Minus(rate, Scaled(m_barrel, Dot(rate, m_barrel)))) * kDegrees;
      const float lag = 0.08f * (1.0f - std::min(speed / 4.0f, 1.0f));
      const float k = seconds / (seconds + lag);
      m_shownTurn = float(std::remainder(m_shownTurn + std::remainder(m_turn - m_shownTurn, 360.0f) * k, 360.0f));
      m_shownTilt += (tilt - m_shownTilt) * k;

      const float dx = -m_shownTurn / kDegreesAcross * sensitivity;
      const float dy = -m_shownTilt / kDegreesDown * sensitivity;
      m_x = 0.5f + (invertX ? -dx : dx);
      m_y = 0.5f + (invertY ? -dy : dy);
    }

    // How much the gyro reports for a turn that gravity can measure, too: from
    // one calm moment to the next, for at least 10 degrees. 1 is right.
    float Scale(int &moves) const
    {
      moves = m_moves;
      return m_moves ? float(m_both / m_gravity) : 1.0f;
    }

    // Mouse movement in counts. A mouse stops at the edges like any pointer.
    void Mouse(float dx, float dy, float sensitivity)
    {
      m_x = std::clamp(m_x + dx / kMouseAcross * sensitivity, 0.0f, 1.0f);
      m_y = std::clamp(m_y + dy / kMouseDown * sensitivity, 0.0f, 1.0f);
    }

  private:
    // As even as only a table is. One reading that is not ends it.
    bool LiesStill(const Vec3 &rate, const Vec3 &accel, float seconds)
    {
      const float v[6] = { rate.x * kDegrees, rate.y * kDegrees, rate.z * kDegrees, accel.x, accel.y, accel.z };
      const float k = std::min(seconds / kLyingMoment, 1.0f);
      bool even = seconds < 0.02f;
      for (int i = 0; i < 6; i++)
      {
        const float d = v[i] - m_even[i], limit = i < 3 ? kLyingGyro : kLyingAccel;
        m_even[i] += d * k;
        m_uneven[i] += (d * d - m_uneven[i]) * k;
        even &= m_uneven[i] < limit * limit && std::fabs(d) < limit * 6.0f;
        even &= i >= 3 || std::fabs(m_even[i]) < kLyingTurn;
      }
      m_quiet = even ? std::min(m_quiet + seconds, kLyingSeconds) : 0.0f;
      return Lying();
    }

    // The vertical turns with the gyro, which is right at once, and slowly
    // follows the acceleration, which is right on average.
    void UpdateUp(const Vec3 &rate, const Vec3 &accel, float seconds)
    {
      const float g = Length(accel);
      const bool usable = g > 0.5f && g < 1.5f;     // or it is being shaken
      const Vec3 measured = usable ? Scaled(accel, -1.0f / g) : m_up;
      if (!m_haveUp)
      {
        if (!usable)
          return;
        m_up = measured;
        m_haveUp = true;
        // Any direction that is level
        const Vec3 any = std::fabs(m_up.y) < 0.9f ? Vec3{ 0.0f, 1.0f, 0.0f } : Vec3{ 0.0f, 0.0f, 1.0f };
        m_ahead = Unit(Minus(any, Scaled(m_up, Dot(any, m_up))));
        return;
      }

      const float speed = Length(rate);
      m_up = Turned(m_up, rate, seconds);
      m_ahead = Turned(m_ahead, rate, seconds);

      if (usable)
      {
        m_settling = std::min(m_settling + seconds, 1.0f);
        const float turning = speed * kDegrees / 60.0f;
        const float trust = std::max(0.0f, 1.0f - std::fabs(g - 1.0f) / 0.3f) / (1.0f + turning * turning);
        const float follow = m_settling < 0.5f ? 0.1f : 2.0f;       // seconds
        const Vec3 error = Cross(measured, m_up);
        m_up = Sum(m_up, Scaled(Minus(measured, m_up), std::min(trust * seconds / follow, 1.0f)));
        // A vertical that is always behind to the same side: that is the zero point
        if (m_settling >= 1.0f)
        {
          m_lean = Minus(m_lean, Scaled(error, trust * seconds * 0.03f / kRadians));
          const float most = 3.0f / 360.0f;
          m_lean = { std::clamp(m_lean.x, -most, most), std::clamp(m_lean.y, -most, most), std::clamp(m_lean.z, -most, most) };
        }
      }
      m_up = Unit(m_up);
      // Righting the vertical does not turn anything around it
      m_ahead = Unit(Minus(m_ahead, Scaled(m_up, Dot(m_ahead, m_up))));
    }

    // Which way something points that is fixed to the controller: degrees to the
    // left of m_ahead
    double Heading(const Vec3 &pointer) const
    {
      return std::atan2(double(Dot(pointer, Cross(m_up, m_ahead))), double(Dot(pointer, m_ahead))) * kDegrees;
    }

    // This is the barrel from now on, and it points at the middle. How far the
    // controller has turned until now stays the same.
    void Middle(const Vec3 &barrel, bool known)
    {
      m_x = m_y = 0.5f;
      m_turn = m_shownTurn = 0.0f;
      if (known && m_haveUp)
      {
        if (m_haveBarrel && std::fabs(Tilt()) < kSteep)
          m_still += std::remainder(Heading(barrel) - Heading(m_barrel), 360.0);
        m_middle = Heading(barrel) - m_still - m_taken;
      }
      m_middleOpen = !m_haveUp;       // set when the vertical is known
      m_barrel = barrel;
      m_haveBarrel = known;
    }

    // For Scale()
    void Compare(const Vec3 &rate, const Vec3 &accel, float seconds)
    {
      m_free = Unit(Turned(m_free, rate, seconds));
      m_since += seconds;
      const float g = Length(accel);
      if (std::fabs(g - 1.0f) > 0.03f || Length(rate) * kDegrees > 6.0f)
      {
        m_calm = 0.0f;
        return;
      }
      const Vec3 up = Scaled(accel, -1.0f / g);
      m_calmUp = m_calm == 0.0f ? up : Unit(Sum(m_calmUp, Scaled(Minus(up, m_calmUp), 0.1f)));
      m_calm += seconds;
      if (m_calm < 0.2f)
        return;
      if (m_haveCalm && m_since < 5.0f)
      {
        const float gravity = Between(m_calmUp, m_lastUp);
        if (gravity > 10.0f && gravity < 60.0f)
        {
          m_both += double(Between(m_free, m_lastUp)) * gravity;
          m_gravity += double(gravity) * gravity;
          m_moves++;
        }
      }
      m_haveCalm = true;
      m_since = 0.0f;
      m_free = m_lastUp = m_calmUp;
    }

    static float Between(const Vec3 &a, const Vec3 &b)
    {
      return std::atan2(Length(Cross(a, b)), Dot(a, b)) * kDegrees;
    }

    // A direction that is fixed in the world, after the controller has turned
    static Vec3 Turned(const Vec3 &v, const Vec3 &rate, float seconds)
    {
      const float speed = Length(rate), angle = speed * seconds;
      if (angle <= 1e-7f)
        return v;
      // Seen from the controller, the world turns the other way
      const Vec3 axis = Scaled(rate, -1.0f / speed);
      const float c = std::cos(angle), s = std::sin(angle);
      return Sum(Sum(Scaled(v, c), Scaled(Cross(axis, v), s)), Scaled(axis, Dot(axis, v) * (1.0f - c)));
    }

    Vec3 RightAxis() const
    {
      if (std::fabs(m_up.x) < 0.7f)
        return Unit({ 1.0f - m_up.x * m_up.x, -m_up.x * m_up.y, -m_up.x * m_up.z });   // x, made level
      const Vec3 r = Cross({ 0.0f, 1.0f, 0.0f }, m_up);    // rolled on its side: level and across the way it points
      return Length(r) > 0.01f ? Unit(r) : Vec3{ 1.0f, 0.0f, 0.0f };
    }

    float m_x = 0.5f, m_y = 0.5f;
    float m_turn = 0.0f;                              // degrees, to the left
    float m_shownTurn = 0.0f, m_shownTilt = 0.0f;
    Vec3 m_up = { 0.0f, 0.0f, 1.0f };
    Vec3 m_barrel = { 0.0f, 1.0f, 0.0f };             // level when it was centred; fixed in the controller
    Vec3 m_zero = { 0.0f, 0.0f, 0.0f };
    Vec3 m_lean = { 0.0f, 0.0f, 0.0f };               // more of the zero point, for the vertical only
    bool m_zeroKnown = false;
    float m_hand = 0.0f;                              // degrees per second
    // Around the vertical, in degrees. A direction that is level and fixed in
    // the room, as the controller sees it, and what does not count of the way it
    // is turned from there: while it lay still, and what m_hand adds up to.
    Vec3 m_ahead = { 0.0f, 1.0f, 0.0f };
    double m_still = 0.0, m_taken = 0.0, m_middle = 0.0;
    bool m_middleOpen = false;
    double m_inHand = 0.0;                            // seconds
    Far m_far;
    float m_even[6] = {}, m_uneven[6] = {};           // on average, and how much they differ from that
    float m_quiet = 0.0f;                             // seconds
    Vec3 m_moment = { 0.0f, 0.0f, 0.0f };             // how it turns, on average over a moment
    bool m_haveUp = false;
    bool m_haveBarrel = false;
    float m_settling = 0.0f;

    // For Scale()
    Vec3 m_free = { 0.0f, 0.0f, 1.0f }, m_lastUp = { 0.0f, 0.0f, 1.0f }, m_calmUp = { 0.0f, 0.0f, 1.0f };
    float m_calm = 0.0f, m_since = 0.0f;              // seconds
    bool m_haveCalm = false;
    double m_both = 0.0, m_gravity = 0.0;
    int m_moves = 0;
  };
}

#endif // INCLUDED_AIMMATH_H
