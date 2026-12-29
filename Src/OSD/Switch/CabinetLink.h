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
 * CabinetLink.h
 *
 * Model3NX2 (December 2026): the cable between two cabinets that run in the
 * same program, for GameShare (see GameShare.h). The network boards of the two
 * (SimNetBoard.cpp) meet here instead of over TCP: nothing to connect, no
 * Wi-Fi in between, and nobody hangs when the other one goes. So do the
 * communication boards of two Model 2 cabinets (Model2Comm.cpp).
 *
 * Both copies of the emulator use the one object that the first one makes. It
 * holds plain data and the standard library's locks only.
 */

#ifndef INCLUDED_CABINETLINK_H
#define INCLUDED_CABINETLINK_H

#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <vector>

class CabinetLink
{
public:
  enum class Meeting { Waiting, Met, SameRole };
  static constexpr int kEnds = 2;

  // Both network boards are being tested by their games. Asked once per frame
  // until they have met. Two masters or two slaves cannot play.
  Meeting Meet(int end, bool master);

  // One frame: gives away the own data and waits for the other's of the same
  // frame, so both run in step. False if there is no other any more: its game
  // has reset the network, or it takes too long.
  bool Exchange(int end, const uint8_t *mine, uint8_t *others, size_t size);

  /*
   * The Model 2 boards make a ring and pass frames of bytes around it. With
   * two of them, whatever one sends is for the other.
   */
  enum class Board { Off, Linking, Linked };
  // The game switches its board on or off, or the board has found the other
  void SetBoard(int end, Board state);
  // Lost if the other board is off, as it would be on the cable
  void Send(int end, const uint8_t *frame, size_t size);
  // The next frame from the other board, at most so many bytes of it. Returns
  // the size, or 0 if there is none. wait: until there is one, or until none
  // is to be expected: the other board is off, or it links up anew.
  size_t Receive(int end, uint8_t *frame, size_t most, bool wait);
  // This board has its picture's data: the two are in step
  void InStep(int end);
  // What the game has set its cabinet to be, as its board sees it
  enum class Role { None, Master, Slave };
  void SetRole(int end, Role role) { m_ends[end].role = role; }
  Role GetRole(int end) const { return m_ends[end].role; }

  // The game has reset its network board, or has given up
  void Leave(int end);

  // For good: nobody waits here any longer
  void Close();
  bool Closed() const { return m_closed; }

  // While the players pause, waiting takes as long as it takes
  void SetPaused(bool paused) { m_paused = paused; }

  // The last frame was exchanged: the two keep the same speed by themselves
  bool Together() const { return m_together; }
  uint32_t Frames() const { return m_frames; }

  // How long this end has waited for the other since it was last asked, in ms
  float TakeWaited(int end);

  // The link that the network board of this copy of the emulator is to use,
  // and which end of it. None: TCP, as on the PC.
  static void Use(CabinetLink *link, int end);
  static CabinetLink *Used(int *end);

private:
  static constexpr int kPatienceMs = 15000;

  struct End
  {
    bool waiting = false, master = false;       // in Meet()
    bool met = false;                           // has not been told yet
    bool in = false;                            // exchanges frames
    std::vector<uint8_t> frames[2];             // given, not taken yet
    int count = 0;
    Board board = Board::Off;
    std::deque<std::vector<uint8_t>> arrived;   // on the cable to this end
    std::atomic<Role> role{ Role::None };
    std::atomic<uint64_t> waitedNs{ 0 };
  };

  static constexpr size_t kMostArrived = 64;

  std::mutex m_mutex;
  std::condition_variable m_changed;
  End m_ends[kEnds];
  std::vector<std::vector<uint8_t>> m_spare;    // memory of frames that were taken
  std::atomic<bool> m_closed{ false };
  std::atomic<bool> m_paused{ false }, m_together{ false };
  std::atomic<uint32_t> m_frames{ 0 };
};

#endif // INCLUDED_CABINETLINK_H
