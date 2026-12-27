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
 * RunState.cpp
 *
 * Model3NX2 (December 2026). See RunState.h.
 */

#ifdef __SWITCH2__

#include "RunState.h"
#include "LogFiles.h"
#include "Notice.h"
#include "StartAnew.h"
#include "SwitchPlatform.h"
#include "ThreadStacks.h"
#include <switch.h>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <exception>
#include <malloc.h>
#include <mutex>
#include <new>
#include <thread>

namespace RunState
{
  const char *volatile doing[WhoCount] = { "nothing yet", "nothing yet" };

  namespace
  {
    // Relative, like ROMs/. The crash report has the whole path (see WriteCrash).
    const char *const kState = "Log/state.txt";
    const char *const kCrash = "Log/crash.txt";

    std::string s_steps;
    char s_last[160] = "starting";        // for the crash report: no std::string there
    u64 s_begin = 0;
    bool s_failed = false;
    bool s_ended = false;

    // The watch over the steps of a start
    constexpr int kSlowSeconds = 10;
    constexpr long long kBackSeconds = 15;      // for the loader. It takes two.
    std::mutex s_stepMutex;               // the steps and what follows
    std::condition_variable s_stepped;
    std::thread s_watch;
    bool s_stopWatch = false;
    bool s_watched = false;               // the present step may not take long
    unsigned s_stepNumber = 0;

    void WriteSteps()
    {
      if (FILE *f = fopen(kState, "wb"))
      {
        fwrite(s_steps.data(), 1, s_steps.size(), f);
        fclose(f);
      }
    }

    std::string Doing()
    {
      return std::string("Drawing: ") + doing[Drawing] + ". Main board: " + doing[MainBoard] + ".";
    }

    std::atomic<unsigned> s_frames{ 0 };
    bool s_playing = false;

    // In MB
    unsigned MemoryInUse()
    {
      return unsigned(mallinfo().uordblks / (1024 * 1024));
    }

    // How the game is getting on: each second at first, later every ten. One
    // that has stopped moving is told apart from one that ended.
    void Pulse(int seconds, unsigned &before, int &stuck)
    {
      const unsigned frames = s_frames;
      stuck = frames == before ? stuck + 1 : 0;
      before = frames;
      if (stuck == 5)
        s_steps += "    no new frame for 5 seconds, after " + std::to_string(frames) + ". " + Doing() + "\n";
      else if (seconds > 60 && seconds % 10)
        return;
      const size_t length = s_steps.size();
      s_steps += "    frame " + std::to_string(frames) + " after " + std::to_string(seconds) + " seconds. " + Doing() + "\n";
      WriteSteps();
      s_steps.resize(length);
    }

    void Watch()
    {
      SwitchPinCurrentThread(4);          // the least busy core, as for the log
      std::unique_lock<std::mutex> lock(s_stepMutex);
      unsigned number = s_stepNumber;
      int waited = 0;
      while (!s_stopWatch)
      {
        if (s_playing)
        {
          unsigned before = 0;
          int stuck = 0;
          for (int seconds = 1; s_playing && !s_stopWatch; seconds++)
          {
            // Counted in turns: a suspended console does not count them
            if (s_stepped.wait_for(lock, std::chrono::seconds(1)) == std::cv_status::timeout && s_playing)
              Pulse(seconds, before, stuck);
          }
          continue;
        }
        if (s_stepped.wait_for(lock, std::chrono::seconds(kSlowSeconds)) != std::cv_status::timeout || number != s_stepNumber)
        {
          number = s_stepNumber;
          waited = 0;
          continue;
        }
        if (!s_watched || waited >= 3)
          continue;
        waited++;
        s_steps += "    still at it after " + std::to_string(waited * kSlowSeconds) + " seconds. " + Doing() + "\n";
        WriteSteps();
      }
    }

    void StopWatch()
    {
      if (!s_watch.joinable())
        return;
      {
        std::lock_guard<std::mutex> lock(s_stepMutex);
        s_stopWatch = true;
      }
      s_stepped.notify_all();
      s_watch.join();
    }

    /*
     * The crash report. The heap, stdio and any lock may be in the middle of
     * something when a program crashes, so this uses none of them: static
     * memory and the file system service only.
     */
    char s_report[12 * 1024];
    size_t s_length = 0;
    char s_reportPath[FS_MAX_PATH];
    FsFileSystem *s_sd = nullptr;

    void Add(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
    void Add(const char *fmt, ...)
    {
      va_list args;
      va_start(args, fmt);
      const int n = vsnprintf(s_report + s_length, sizeof(s_report) - s_length, fmt, args);
      va_end(args);
      if (n > 0)
        s_length = s_length + n < sizeof(s_report) ? s_length + n : sizeof(s_report) - 1;
    }

    bool Query(u64 address, MemoryInfo &info)
    {
      u32 page = 0;
      return R_SUCCEEDED(svcQueryMemory(&info, &page, address));
    }

    bool Readable(u64 address, u64 size)
    {
      MemoryInfo info = {};
      return Query(address, info) && (info.perm & Perm_R) && !(info.attr & MemAttr_IsUncached) &&
             address >= info.addr && address + size <= info.addr + info.size;
    }

    // Where this program's own code is
    MemoryInfo Code()
    {
      MemoryInfo info = {};
      Query(reinterpret_cast<u64>(&Query), info);
      return info;
    }

    // An address with the instructions around it, which find the place in the
    // .elf even when it was built on another computer
    void AddPlace(const char *name, u64 address, const MemoryInfo &code)
    {
      Add("%s %016lx", name, (unsigned long)address);
      if (address >= code.addr && address < code.addr + code.size)
        Add(" = program + 0x%lx", (unsigned long)(address - code.addr));
      if (!(address & 3) && address >= 8 && Readable(address - 8, 16))
      {
        const u32 *words = reinterpret_cast<const u32 *>(address - 8);
        Add("  [%08x %08x > %08x %08x]", words[0], words[1], words[2], words[3]);
      }
      Add("\n");
    }

    void AddMemory(const char *name, u64 address)
    {
      MemoryInfo info = {};
      if (Query(address, info))
        Add("%s: %016lx, size 0x%lx, type 0x%x, attributes 0x%x, permission 0x%x\n", name, (unsigned long)info.addr,
            (unsigned long)info.size, info.type, info.attr, info.perm);
    }

    // Return addresses that are still on the stack: the code keeps no frame
    // pointers. Some are left over from earlier calls.
    void AddStack(u64 sp, const MemoryInfo &code)
    {
      MemoryInfo stack = {};
      if ((sp & 7) || !Query(sp, stack) || !(stack.perm & Perm_R))
        return;
      const u64 end = stack.addr + stack.size;
      int found = 0;
      for (u64 at = sp; at + 8 <= end && at < sp + 16 * 1024 && found < 40; at += 8)
      {
        const u64 value = *reinterpret_cast<const u64 *>(at);
        if ((value & 3) || value < code.addr + 4 || value >= code.addr + code.size)
          continue;
        const u32 before = *reinterpret_cast<const u32 *>(value - 4);
        if ((before & 0xfc000000) == 0x94000000 || (before & 0xfffffc1f) == 0xd63f0000)   // bl, blr
        {
          AddPlace("  from", value, code);
          found++;
        }
      }
    }

    void FindCard()
    {
      s_sd = fsdevGetDeviceFileSystem("sdmc");
      const char *root = strchr(SWITCH_SUPERMODEL_ROOT, '/');     // without "sdmc:"
      snprintf(s_reportPath, sizeof(s_reportPath), "%s/%s", root ? root : "", kCrash);
    }

    void WriteCrash()
    {
      if (!s_sd)
        FindCard();                       // before Begin()
      if (!s_sd)
        return;
      fsFsDeleteFile(s_sd, s_reportPath);
      FsFile file;
      if (R_FAILED(fsFsCreateFile(s_sd, s_reportPath, s64(s_length), 0)) ||
          R_FAILED(fsFsOpenFile(s_sd, s_reportPath, FsOpenMode_Write, &file)))
        return;
      fsFileWrite(&file, 0, s_report, s_length, FsWriteOption_Flush);
      fsFileClose(&file);
      fsFsCommit(s_sd);
    }

    std::atomic<bool> s_reported{ false };      // one report per run, the first

    void AddDoing()
    {
      Add("Drawing: %s. Main board: %s.\n", doing[Drawing], doing[MainBoard]);
      unsigned threads = 0;
      const unsigned deepest = ThreadStacksDeepest(&threads);
      Add("Driver threads: %u, deepest stack %u KB\n", threads, deepest);
    }

    // An exception nobody catches, such as no memory left
    [[noreturn]] void Terminated()
    {
      if (!s_reported.exchange(true))
      {
        s_length = 0;
        Add("The program gave up (C++ exception) while: %s\n", s_last);
        if (std::exception_ptr e = std::current_exception())
        {
          try { std::rethrow_exception(e); }
          catch (const std::exception &x) { Add("Reason: %s\n", x.what()); }
          catch (...) { Add("Reason: unknown\n"); }
        }
        AddStack(reinterpret_cast<u64>(__builtin_frame_address(0)), Code());
        AddDoing();
        WriteCrash();
      }
      abort();
    }

    bool Read(const std::string &path, std::string &text)
    {
      text.clear();
      FILE *f = fopen(path.c_str(), "rb");
      if (!f)
        return false;
      char part[4096];
      size_t n;
      while ((n = fread(part, 1, sizeof(part), f)) > 0 && text.size() < 4 * 1024 * 1024)
        text.append(part, n);
      fclose(f);
      return true;
    }

    // What the last run left, if it did not end as it should
    void Collect()
    {
      std::string state, crash, more;
      const bool hadState = Read(kState, state);
      const bool crashed = Read(kCrash, crash);
      remove(kState);
      remove(kCrash);
      if (!hadState && !crashed)
        return;

      // Lines are "S 1234 ms: what"; the last one is where it ended
      bool ownLog = false;
      char stage = 0;
      long long handedOver = 0;           // to the homebrew loader (Handover.cpp), or
      bool inPlace = false;               // to the program itself (StartAnew.cpp)
      int starts = 0;                     // of the program after that: this one, and
                                          // one before it if the loader did its part
      std::string last;
      for (size_t at = 0; at < state.size();)
      {
        size_t end = state.find('\n', at);
        if (end == std::string::npos)
          end = state.size();
        const std::string line = state.substr(at, end - at);
        const size_t colon = line.find(": ");
        if (line.compare(0, 2, "H ") == 0 || line.compare(0, 2, "I ") == 0)
        {
          handedOver = atoll(line.c_str() + 2);
          inPlace = line[0] == 'I';
        }
        else if (line.compare(0, 2, "N ") == 0)
          starts++;
        else if (line.size() > 2 && line[0] != ' ' && line[1] == ' ' && colon != std::string::npos)
        {
          stage = line[0];
          last = line.substr(colon + 2);
          ownLog |= stage == char(Stage::Starting);
        }
        at = end + 1;
      }
      const bool starting = stage == char(Stage::Chosen) || stage == char(Stage::Starting);
      const bool playing = !crashed && stage == char(Stage::Playing);
      if (!crashed && (stage == 0 || stage == char(Stage::GameList)))
        return;
      const bool ending = stage == char(Stage::Ending);
      if (!crashed && ending && handedOver && llabs((long long)time(nullptr) - handedOver) <= kBackSeconds)
        return;                           // the usual way back to the game list
      if (playing)
      {
        // Nobody can tell from here. The player can.
        LogFiles::Append(LogFiles::kProblems, LogFiles::Heading("the run before this one ended in the middle of a game") + "What it was doing:\n" + state +
          "\nWas it closed from the HOME Menu? Then all is well. If not, it crashed at this point.\n\n---- end of Supermodel.log\n" + LogFiles::Newest(LogFiles::kGames, 25));
        return;
      }

      // The end of the other two logs is enough here: they are still there, and
      // the heading says which part of them it was
      std::string report = LogFiles::Heading(crashed ? "the run before this one crashed" : stage == char(Stage::Failed) ? "the last game did not start" :
                                             ending ? "the program did not come back to the game list" : "the run before this one ended too early");
      report += "What it was doing:\n" + state + "\n";
      report += crashed ? crash + "\n" : stage == char(Stage::Failed) ? "" :
                inPlace ? "The game had ended as it should, and the program was to start anew by itself. That did not happen.\n" :
                starts > 1 ? "The game had ended as it should, and the homebrew loader started the program again. It did not get as far as the game list.\n" :
                handedOver ? "The game had ended as it should, and the homebrew loader was to start the program again. That did not happen.\n" :
                "It ended there without a crash report: closed from the HOME Menu, or ended by the system.\n";
      report += "\n---- end of System.log\n" + LogFiles::Newest(LogFiles::kSystem, 40);
      if (ownLog)
        report += "\n---- end of Supermodel.log\n" + LogFiles::Newest(LogFiles::kGames, 60);
      // Better the other way than the same again
      if (inPlace && ending && LogFiles::Append(StartAnew::kGiveUp, "The way back to the game list did not work once. The homebrew loader does it now.\n"
                                                                    "Delete this file to try it the other way again.\n"))
        report += "\nFrom now on the homebrew loader does it, until Log/loader.txt is deleted.\n";
      LogFiles::Append(LogFiles::kProblems, report);

      // The player has been told of a failure already
      if (stage != char(Stage::Failed) && (crashed || starting) && !Read(Notice::File(), more))
        Notice::Leave(std::string(crashed ? "The program crashed" : "The program ended") + (last.empty() ? "" : " while: " + last) + ".\n\n"
          "Starting the game again may work. What is known about it is in Log/Problem.log on the SD card.");
    }
  }

  // The program ends itself: the graphics driver does that when it is lost
  void OnGivingUp(const char *how, const char *why)
  {
    if (s_ended || s_reported.exchange(true))
      return;
    s_length = 0;
    Add("The program gave up (%s) while: %s\n", how, s_last);
    if (why && *why)
      Add("Reason: %s\n", why);
    AddStack(reinterpret_cast<u64>(__builtin_frame_address(0)), Code());
    WriteCrash();
    AddDoing();
    WriteCrash();
  }

  void OnException(const ThreadExceptionDump &dump)
  {
    if (s_reported.exchange(true))
      return;
    s_length = 0;
    const MemoryInfo code = Code();
    Add("The program crashed while: %s\n", s_last);
    Add("Error 0x%x, address %016lx, esr 0x%x\n", dump.error_desc, (unsigned long)dump.far.x, dump.esr);
    AddMemory("Memory at the address", dump.far.x);
    AddMemory("Program", code.addr);
    AddPlace("pc", dump.pc.x, code);
    AddPlace("lr", dump.lr.x, code);
    for (int i = 0; i < 29; i++)
      Add("x%-2d %016lx%s", i, (unsigned long)dump.cpu_gprs[i].x, i % 4 == 3 ? "\n" : "  ");
    Add("sp %016lx\n", (unsigned long)dump.sp.x);
    WriteCrash();                         // in case reading the stack goes wrong
    AddStack(dump.sp.x, code);
    WriteCrash();
    AddDoing();
    WriteCrash();
  }

  void Begin()
  {
    s_begin = armGetSystemTick();
    LogFiles::Prepare();
    Collect();
    s_steps = SWITCH_APP_NAME " " SWITCH_APP_VERSION "\n";
    FindCard();
    std::set_terminate(Terminated);
  }

  void Step(Stage stage, const std::string &what)
  {
    std::lock_guard<std::mutex> lock(s_stepMutex);
    // The controller screen waits for the player, who may take all day
    s_watched = (stage == Stage::Starting || stage == Stage::Chosen || stage == Stage::Closing) && what.find("controller screen") == std::string::npos;
    s_playing = stage == Stage::Playing;
    if (stage == Stage::Chosen)
      s_frames = 0;
    s_stepNumber++;
    if ((s_watched || s_playing) && !s_watch.joinable() && !s_stopWatch)
      s_watch = std::thread(Watch);
    s_stepped.notify_all();
    snprintf(s_last, sizeof(s_last), "%s", what.c_str());
    s_failed = stage == Stage::Failed;
    char start[48];
    snprintf(start, sizeof(start), "%c %llu ms: ", char(stage), (unsigned long long)(armTicksToNs(armGetSystemTick() - s_begin) / 1000000));
    s_steps += start + what;
    if (stage == Stage::Chosen || stage == Stage::Playing)
      s_steps += " (" + std::to_string(MemoryInUse()) + " MB in use)";
    s_steps += "\n";
    WriteSteps();
  }

  void Frame()
  {
    s_frames.fetch_add(1, std::memory_order_relaxed);
  }

  const char *Now()
  {
    return s_last;
  }

}

// For ThreadStacks.c: what the program is doing when it makes a thread
extern "C" void RunStateCopy(char *text, size_t size)
{
  snprintf(text, size, "%s", RunState::Now());
}

namespace RunState
{
  void End(bool toGameList)
  {
    if (toGameList && !s_failed)
      Step(Stage::Ending, "ending the program, to come back to the game list");
    StopWatch();
    s_ended = true;
    snprintf(s_last, sizeof(s_last), "ending the program");
    if (!s_failed && !toGameList)
      remove(kState);
  }
}

// Called by libounce when the program crashes, on a stack of its own. What
// happens after it is what would have happened without it.
extern "C"
{
  alignas(16) u8 __nx_exception_stack[32 * 1024];
  u64 __nx_exception_stack_size = sizeof(__nx_exception_stack);
  // kaiHEN's plugins (cheats, FPS counters) can count as a debugger, and then
  // there would be no report
  u32 __nx_exception_ignoredebug = 1;

  void __libnx_exception_handler(ThreadExceptionDump *dump)
  {
    RunState::OnException(*dump);
  }

  // --wrap in Makefile.switch2: these end the program without an exception
  [[noreturn]] void __real_abort(void);
  [[noreturn]] void __real_exit(int code);
  [[noreturn]] void __real___assert_func(const char *file, int line, const char *function, const char *what);
  [[noreturn]] void __real_diagAbortWithResult(Result rc);

  [[noreturn]] void __wrap_abort(void)
  {
    RunState::OnGivingUp("abort", "");
    __real_abort();
  }

  [[noreturn]] void __wrap_exit(int code)
  {
    char text[32];
    snprintf(text, sizeof(text), "code %d", code);
    RunState::OnGivingUp("exit", text);
    __real_exit(code);
  }

  [[noreturn]] void __wrap___assert_func(const char *file, int line, const char *function, const char *what)
  {
    char text[256];
    snprintf(text, sizeof(text), "%s:%d %s: %s", file ? file : "?", line, function ? function : "", what ? what : "");
    RunState::OnGivingUp("assert", text);
    __real___assert_func(file, line, function, what);
  }

  [[noreturn]] void __wrap_diagAbortWithResult(Result rc)
  {
    char text[32];
    snprintf(text, sizeof(text), "error 0x%x", rc);
    RunState::OnGivingUp("system library", text);
    __real_diagAbortWithResult(rc);
  }
}

#endif // __SWITCH2__
