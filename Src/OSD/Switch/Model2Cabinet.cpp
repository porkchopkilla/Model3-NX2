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
 * Model2Cabinet.cpp
 *
 * Model3NX2 (December 2026). See Model2Cabinet.h.
 */

#if defined(__SWITCH2__) || defined(MODEL2_CABINET_LINK)

#include "Model2Cabinet.h"
#include "Game.h"
#include "Model2/Model2.h"
#include "OSD/Logger.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

using namespace Model2Settings;

namespace
{
  constexpr int kFramesPerSecond = 60;
  constexpr int kLook = 15;                     // looks at the settings so often
  constexpr int kSteady = 2 * kFramesPerSecond;
  constexpr int kPatience = 90 * kFramesPerSecond;

  bool IsGame(const Game &game, const char *name)
  {
    return game.name == name || game.parent == name;
  }
}

bool Model2Cabinet::CanLink(const Game &game)
{
  if (game.platform != Game::PLATFORM_MODEL2)
    return false;
  if (game.name == "vonr")                      // the screen that spectators watch
    return false;
  for (const char *name : { "daytona", "srallyc", "manxtt", "motoraid", "indy500", "stcc", "overrev", "sgt24h", "von", "waverunr" })
  {
    if (IsGame(game, name))
      return true;
  }
  return false;
}

const char *Model2Cabinet::Steps(const Game &game)
{
  static const struct { const char *game, *steps; } known[] = {
    { "daytona",  "GAME SYSTEM: LINK ID to MASTER here and to SLAVE there, CAR NUMBER to 1 here and to 2 there" },
    { "srallyc",  "GAME ASSIGNMENTS: LINK TYPE to CAR 1 (MASTER) here and to CAR 2 there" },
    { "manxtt",   "GAME ASSIGNMENTS: CABINET TYPE to TWIN, LINK TYPE to MASTER here and to SLAVE there" },
    { "stcc",     "GAME ASSIGNMENTS: LINK TYPE to CAR 1 here and to CAR 2 there" },
    { "motoraid", "GAME ASSIGNMENTS: NETWORK TYPE to MASTER here and to SLAVE there, CABINET ID to 1 here and to 2 there" },
    { "indy500",  "GAME ASSIGNMENTS: NETWORK TYPE to MASTER here and to SLAVE there, CABINET ID to 1 here and to 2 there" },
    { "waverunr", "GAME ASSIGNMENTS: NETWORK TYPE to MASTER here and to SLAVE there, CABINET ID to 1 here and to 2 there" },
  };
  for (const auto &k : known)
  {
    if (IsGame(game, k.game))
      return k.steps;
  }
  return "GAME ASSIGNMENTS: this cabinet is the MASTER with number 1, the other one a SLAVE with number 2";
}

Model2Cabinet::Model2Cabinet(CModel2 *model2, int cabinet)
  : m_model2(model2),
    m_cabinet(cabinet)
{
}

// place 0: where all games but Daytona have only one, 1: the I/O board's EEPROM
std::vector<uint8_t> Model2Cabinet::Read(int place) const
{
  std::vector<uint8_t> memory;
  if (place == 1)
    memory.assign(m_model2->GetIOBoardEEPROM(), m_model2->GetIOBoardEEPROM() + 0x80);
  else if (!m_layout || m_layout->place == Layout::EEPROM)
  {
    const UINT16 *const words = m_model2->GetEEPROM().Contents();
    for (int i = 0; i < 64; i++)
    {
      memory.push_back(uint8_t(words[i]));
      memory.push_back(uint8_t(words[i] >> 8));
    }
  }
  else
  {
    const std::vector<uint8_t> &all = m_model2->GetBackupRAM();
    memory.assign(all.begin(), all.begin() + std::min(all.size(), Size(*m_layout)));
  }
  return memory;
}

void Model2Cabinet::Write(int place, const std::vector<uint8_t> &memory)
{
  if (place == 1)
    std::copy(memory.begin(), memory.end(), m_model2->GetIOBoardEEPROM());
  else if (m_layout->place == Layout::EEPROM)
  {
    for (unsigned i = 0; i < 64; i++)
      m_model2->GetEEPROM().SetRegister(i, UINT16(memory[i * 2] | memory[i * 2 + 1] << 8));
  }
  else
    std::copy(memory.begin(), memory.end(), m_model2->GetBackupRAM().begin());
}

void Model2Cabinet::GiveUp(const char *why)
{
  InfoLog("Linked cabinet %d: %s. It has to be set in the test menu.", m_cabinet + 1, why);
  m_state = ByHand;
  m_step = Done;
}

void Model2Cabinet::Start()
{
  const Game &game = m_model2->GetGame();
  m_layout = nullptr;
  for (int i = 0; i < kLayouts && !m_layout; i++)
  {
    if (IsGame(game, Layouts()[i].game))
      m_layout = &Layouts()[i];
  }
  if (!m_layout)
    return GiveUp("the settings of this game are not known");
  m_state = Working;
  m_step = Waiting;
  m_frames = m_steady = m_tries = 0;
  if (!Change())
    InfoLog("Linked cabinet %d: waiting for the game's own settings", m_cabinet + 1);
}

// Changes the settings if the game has some. False: it has none yet.
bool Model2Cabinet::Change()
{
  bool any = false, changed = false;
  const int places = m_layout->place == Layout::BackupAndIOBoard ? 2 : 1;
  for (int place = 0; place < places; place++)
  {
    std::vector<uint8_t> memory = Read(place);
    const int copies = place == 1 ? 1 : Copies(*m_layout);
    bool here = false;
    for (int i = 0; i < copies; i++)
    {
      if (!Valid(*m_layout, memory.data(), i))
        continue;
      any = true;
      if (IsSet(*m_layout, memory.data(), i, m_cabinet))
        continue;
      Set(*m_layout, memory.data(), i, m_cabinet);
      here = true;
    }
    if (here)
      Write(place, memory);
    changed |= here;
  }
  if (!any)
    return false;
  InfoLog("Linked cabinet %d: %s", m_cabinet + 1, changed ? (m_cabinet ? "set up as the slave" : "set up as the master") : "it is set up already");
  m_step = Checking;
  m_state = Ready;
  m_frames = 0;
  m_changed = changed;
  return true;
}

bool Model2Cabinet::Frame()
{
  if (m_step == Done)
    return false;
  m_frames++;
  switch (m_step)
  {
  case Waiting:
  {
    if (m_frames % kLook != 0)
      return false;
    bool same = true;
    const int places = m_layout->place == Layout::BackupAndIOBoard ? 2 : 1;
    for (int place = 0; place < places; place++)
    {
      std::vector<uint8_t> memory = Read(place);
      same &= memory == m_seen[place];
      m_seen[place].swap(memory);
    }
    m_steady = same ? m_steady + kLook : 0;
    // The game writes them byte by byte: not before that is over
    if (m_steady >= kSteady && Change())
      return m_changed;
    if (m_frames > kPatience)
      GiveUp("the game has not written settings that are understood");
    return false;
  }

  case Checking:
    // Has the game taken them, or its own again?
    if (m_frames < 10 * kFramesPerSecond)
      return false;
    m_step = Done;
    if (IsSet(*m_layout, Read(0).data(), 0, m_cabinet))
      return false;
    if (++m_tries >= 3)
      GiveUp("the game does not take the settings");
    else
    {
      InfoLog("Linked cabinet %d: the game has put others in the place of its settings", m_cabinet + 1);
      m_state = Working;
      m_step = Waiting;
      m_frames = m_steady = 0;
    }
    return false;

  default:
    return false;
  }
}

void Model2Cabinet::Report() const
{
  char who[24];
  snprintf(who, sizeof(who), "Linked cabinet %d", m_cabinet + 1);
  Report(m_model2, who);
}

void Model2Cabinet::Report(CModel2 *model2, const char *who)
{
  const UINT16 *const words = model2->GetEEPROM().Contents();
  std::string line;
  char text[8];
  int used = 0;
  for (int i = 0; i < 64; i++)
    used += words[i] != 0xffff;
  if (used)
  {
    for (int i = 0; i < 128; i++)
    {
      snprintf(text, sizeof(text), "%02X", unsigned(words[i / 2] >> (i & 1 ? 8 : 0)) & 0xff);
      line += text;
      if (i % 4 == 3)
        line += ' ';
    }
    InfoLog("%s: its EEPROM is %s", who, line.c_str());
    line.clear();
  }
  const std::vector<uint8_t> &backup = model2->GetBackupRAM();
  if (std::all_of(backup.begin(), backup.begin() + std::min<size_t>(backup.size(), 128), [](uint8_t byte) { return byte == 0xff; }))
    return;
  for (size_t i = 0; i < 128 && i < backup.size(); i++)
  {
    snprintf(text, sizeof(text), "%02X", unsigned(backup[i]));
    line += text;
    if (i % 4 == 3)
      line += ' ';
  }
  InfoLog("%s: its memory begins with %s", who, line.c_str());
}

#endif // __SWITCH2__
