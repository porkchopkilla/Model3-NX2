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
 * Handover.cpp
 *
 * Model3NX2 (December 2026). See Handover.h.
 *
 * The checks run after main(), the destructors and the end of the graphics
 * driver. Nothing in here may need any of them: no static objects.
 */

#ifdef __SWITCH2__

#include "Handover.h"
#include "LogFiles.h"
#include "Notice.h"
#include "StartAnew.h"
#include "SwitchPlatform.h"
#include "ThreadStacks.h"

#include <switch.h>
#include <switch2/kernel/svc.h>
#define SDL_MAIN_HANDLED
#include <SDL2/SDL.h>
#include <fcntl.h>
#include <unistd.h>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>

namespace StartAnew
{
  void KeepData();                        // StartAnew.cpp
}

extern "C"
{
  // 1: libounce ends the whole process in the way the system wants it, and does
  // not go back to the homebrew loader
  extern u32 __nx_applet_exit_mode;
  void __real___nx_win_exit(void);
  // Of libounce: gives back the stacks of threads that ended and that nobody
  // waited for. It does so itself, but a little later than we look.
  void _threadReleaseExited(void) __attribute__((weak));
}

namespace Handover
{
  namespace
  {
    u64 s_freeThreads = 0;                // at the start, as the next one
    u64 s_oddAtStart = 0;                 // what the system's services hold anyway
    unsigned s_freeHandles = 0;
    bool s_begun = false, s_gameShare = false, s_returning = false;
    int s_log = -1;

    void Say(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
    void Say(const char *fmt, ...)
    {
      char text[320];
      va_list args;
      va_start(args, fmt);
      const int n = vsnprintf(text, sizeof(text), fmt, args);
      va_end(args);
      if (n > 0 && s_log >= 0)
        write(s_log, text, size_t(n) < sizeof(text) ? size_t(n) : sizeof(text) - 1);
    }

    u64 FreeThreads()
    {
      u64 count = 0;
      return R_SUCCEEDED(svcGetInfo(&count, InfoType_FreeThreadCount, CUR_PROCESS_HANDLE, 0)) ? count : 0;
    }

    // How many more things of the system the program may hold. Counted by taking
    // them all, so only while nobody else needs one.
    unsigned FreeHandles()
    {
      static Handle taken[4096];
      unsigned count = 0;
      u64 handle = 0;
      while (count < 4096 && R_SUCCEEDED(svcGetInfo(&handle, InfoType_ResourceLimit, INVALID_HANDLE, 0)) && Handle(handle) != INVALID_HANDLE)
        taken[count++] = Handle(handle);
      for (unsigned i = 0; i < count; i++)
        svcCloseHandle(taken[i]);
      return count;
    }

    // Of the program itself, in KB, what a service or the graphics chip still
    // uses: the loader cannot take that away
    unsigned ProgramLent()
    {
      u64 at = reinterpret_cast<u64>(&s_begun), lent = 0;
      MemoryInfo info = {};
      u32 page = 0;
      if (R_FAILED(svcQueryMemory(&info, &page, at)))
        return 0;
      const u32 type = info.type;
      // Its variables are one block, or several if some of it is lent
      while (info.addr && R_SUCCEEDED(svcQueryMemory(&info, &page, info.addr - 1)) && info.type == type)
        at = info.addr;
      while (R_SUCCEEDED(svcQueryMemory(&info, &page, at)) && info.type == type)
      {
        if (info.ipc_refcount || info.device_refcount || (info.attr & (MemAttr_IsIpcMapped | MemAttr_IsDeviceMapped | MemAttr_IsUncached)))
          lent += info.size;
        if (info.addr + info.size <= at)
          break;
        at = info.addr + info.size;
      }
      return unsigned(lent / 1024);
    }

    /*
     * Memory. The loader uses the same heap for the next program. Every page
     * has to be ordinary memory: not lent to anybody, not known to the graphics
     * chip, readable and writable.
     */
    constexpr u32 kPrepared = 0x20;       // for the graphics chip, see GuestScreen.cpp

    struct Odd
    {
      unsigned blocks = 0;
      u64 bytes = 0;
      MemoryInfo first = {};
    };

    bool Plain(const MemoryInfo &info)
    {
      return info.type == MemType_Heap && info.perm == Perm_Rw && !info.attr && !info.ipc_refcount && !info.device_refcount;
    }

    template <typename What>
    void EachOdd(What what)
    {
      if (!envHasHeapOverride())
        return;
      u64 at = reinterpret_cast<u64>(envGetHeapOverrideAddr());
      const u64 end = at + envGetHeapOverrideSize();
      while (at < end)
      {
        MemoryInfo info = {};
        u32 page = 0;
        if (R_FAILED(svcQueryMemory(&info, &page, at)) || info.addr + info.size <= at)
          return;
        if (!Plain(info))
        {
          const u64 to = info.addr + info.size < end ? info.addr + info.size : end;
          info.addr = at;
          info.size = to - at;
          what(info);
        }
        at = info.addr + info.size;
      }
    }

    Odd LookAtMemory()
    {
      Odd odd;
      EachOdd([&](const MemoryInfo &info) {
        if (!odd.blocks++)
          odd.first = info;
        odd.bytes += info.size;
      });
      return odd;
    }

    void SayMemory()
    {
      int left = 12;
      EachOdd([&](const MemoryInfo &info) {
        if (left-- > 0)
          Say("  %010lx, %lu KB: type %x, attributes %x, permission %x, lent %u, graphics %u\n", (unsigned long)info.addr,
              (unsigned long)(info.size / 1024), info.type, info.attr, info.perm, info.ipc_refcount, info.device_refcount);
      });
    }

    // What the graphics driver would have undone if it had come to it. The
    // system refuses as long as anybody still uses the memory.
    void Repair()
    {
      EachOdd([](const MemoryInfo &info) {
        void *const memory = reinterpret_cast<void *>(info.addr);
        if (info.attr & MemAttr_IsUncached)
          svcSetMemoryAttribute(memory, info.size, MemAttr_IsUncached, 0);
        if (info.attr & kPrepared)
          svcUnknown80(memory, info.size, kPrepared, 0);
      });
    }

    /*
     * Threads. libounce writes the handle of each into the thread's own page,
     * where it stays until another thread takes the place.
     */
    struct Threads
    {
      unsigned running = 0, ended = 0;
      u64 stacks = 0;                     // of the running ones, in bytes
    };

    // A running thread keeps its stack from everybody else
    u64 StackOf(u64 thread, Handle handle)
    {
      MemoryInfo info = {};
      u32 page = 0;
      if (!thread || (thread & 7) || R_FAILED(svcQueryMemory(&info, &page, thread)) || !(info.perm & Perm_R) ||
          thread + sizeof(Thread) > info.addr + info.size)
        return 0;
      const Thread *const t = reinterpret_cast<const Thread *>(thread);
      if (t->handle != handle || R_FAILED(svcQueryMemory(&info, &page, reinterpret_cast<u64>(t->stack_mem))) || !(info.attr & MemAttr_IsBorrowed))
        return 0;
      return info.size;
    }

    Threads LookAtThreads()
    {
      struct Vars { u32 magic; Handle handle; u64 thread, rest[2]; };
      constexpr u32 kMagic = 0x21545624;  // "!TV$"
      constexpr u64 kSlot = 0x200;
      static_assert(sizeof(Vars) == 0x20, "as in libounce's internal.h");
      Threads threads;
      const u64 own = reinterpret_cast<u64>(armGetTls()) & ~(kSlot - 1);
      for (u64 at = 0;;)
      {
        MemoryInfo info = {};
        u32 page = 0;
        if (R_FAILED(svcQueryMemory(&info, &page, at)))
          break;
        if (info.type == MemType_ThreadLocal && (info.perm & Perm_R))
        {
          for (u64 slot = info.addr; slot + kSlot <= info.addr + info.size; slot += kSlot)
          {
            Vars vars;
            memcpy(&vars, reinterpret_cast<const void *>(slot + kSlot - sizeof(vars)), sizeof(vars));
            u64 id = 0;
            if (slot == own || vars.magic != kMagic || vars.handle == INVALID_HANDLE || vars.handle == envGetMainThreadHandle() ||
                R_FAILED(svcGetThreadId(&id, vars.handle)))
              continue;
            if (R_SUCCEEDED(svcWaitSynchronizationSingle(vars.handle, 0)))
              threads.ended++;            // libounce or the loader tidies it up
            else
            {
              threads.running++;
              threads.stacks += StackOf(vars.thread, vars.handle);
            }
          }
        }
        if (info.addr + info.size <= at)
          break;
        at = info.addr + info.size;
      }
      return threads;
    }

    // An address of this program, with the instructions around it. They find the
    // place in a program that was built on another computer.
    void SayPlace(const char *what, u64 address, const MemoryInfo &code)
    {
      if (address < code.addr + 8 || address + 8 > code.addr + code.size || (address & 3))
        return;
      const u32 *const words = reinterpret_cast<const u32 *>(address - 8);
      Say("  %s program + 0x%lx  [%08x %08x > %08x %08x]\n", what, (unsigned long)(address - code.addr), words[0], words[1], words[2], words[3]);
    }

    void SayThread(const ThreadLeft *thread)
    {
      Say("Back to the game list: thread %u is left%s. Made by %u after %u ms, while: %s. For: %s\n", thread->number,
          thread->waiting ? ", waiting" : "", thread->maker, thread->ms, thread->during, thread->name[0] ? thread->name : "?");
      MemoryInfo code = {};
      u32 page = 0;
      if (R_FAILED(svcQueryMemory(&code, &page, reinterpret_cast<u64>(&SayThread))))
        return;
      SayPlace("begins at", thread->code, code);
      SayPlace("with", thread->words[0], code);
      SayPlace("and", thread->words[1], code);
      // Where it waits: return addresses, as in the crash report
      int found = 0;
      for (u64 at = thread->sp; thread->waiting && at + 8 <= thread->top && found < 12; at += 8)
      {
        const u64 value = *reinterpret_cast<const u64 *>(at);
        if ((value & 3) || value < code.addr + 8 || value + 8 > code.addr + code.size)
          continue;
        const u32 before = *reinterpret_cast<const u32 *>(value - 4);
        if ((before & 0xfc000000) != 0x94000000 && (before & 0xfffffc1f) != 0xd63f0000)       // bl, blr
          continue;
        SayPlace("from", value, code);
        found++;
      }
    }

    // At the very start: the loader has done its part
    void NoteStart()
    {
      const int f = open(SWITCH_SUPERMODEL_ROOT "/Log/state.txt", O_RDWR | O_APPEND);
      if (f < 0)
        return;
      char text[128] = "";
      const off_t size = lseek(f, 0, SEEK_END);
      lseek(f, size > 100 ? size - 100 : 0, SEEK_SET);
      const ssize_t n = read(f, text, sizeof(text) - 1);
      if (n > 0 && strstr(text, "\nH "))
      {
        static const char note[] = "N 0 s: the program was started\n";
        write(f, note, sizeof(note) - 1);
      }
      close(f);
    }

    // The next start tells from this whether the loader came back in time
    void NoteTime()
    {
      const int f = open("Log/state.txt", O_WRONLY | O_APPEND);
      if (f < 0)
        return;
      char text[64];
      const int n = snprintf(text, sizeof(text), "H %lld s: the loader takes over\n", (long long)time(nullptr));
      write(f, text, size_t(n));
      close(f);
    }

    void Check()
    {
      if (!s_returning)
        return;                           // nothing comes after this
      // Some of it comes back a moment after it was given up. GameShare has
      // more of that, and the system's services take their time.
      const u64 from = armGetSystemTick();
      const auto waited = [from] { return double(armTicksToNs(armGetSystemTick() - from)) / 1e6; };
      if (s_gameShare)
        svcSleepThread(500000000);
      const double patience = s_gameShare ? 3000.0 : 500.0;
      if (_threadReleaseExited)
        _threadReleaseExited();
      for (int i = 0; i < 50 && ProgramLent(); i++)
        svcSleepThread(10000000);
      Odd odd = LookAtMemory();
      const Odd before = odd;
      Threads threads = LookAtThreads();
      unsigned ended = 0;
      if (threads.running)
      {
        // One that is about to end gets its time. What still waits then does so
        // for ever: everything that could wake it is gone. The loader would only
        // stop it, and the program, started anew in the same memory, may come to
        // wait at the very same address. The system could then wake the wrong one.
        while (threads.running && waited() < (s_gameShare ? 700.0 : 200.0))
        {
          svcSleepThread(20000000);
          threads = LookAtThreads();
        }
        if (threads.running)
          ended = ThreadStacksEndLeft(SayThread, false);
        odd = LookAtMemory();
        threads = LookAtThreads();
      }
      while ((odd.bytes > s_oddAtStart || threads.running) && waited() < patience)
      {
        Repair();
        if (_threadReleaseExited)
          _threadReleaseExited();
        svcSleepThread(20000000);
        odd = LookAtMemory();
        threads = LookAtThreads();
      }
      const long long missing = (long long)s_freeThreads - (long long)FreeThreads();
      const bool clean = odd.bytes <= s_oddAtStart && !threads.running;
      Say("Over the homebrew loader: %u KB of memory in use (%u KB at first, %u KB when the program started), %u KB of the program, "
          "%u threads running, %u ended, %u made to end, %lld fewer free, %u handles free (%u when it started), after %.0f ms\n",
          unsigned(odd.bytes / 1024), unsigned(before.bytes / 1024), unsigned(s_oddAtStart / 1024), ProgramLent(), threads.running,
          threads.ended, ended, missing, FreeHandles(), s_freeHandles, waited());
      if (!clean)
        SayMemory();
      // The loader can put threads aside, with their stacks, but nothing else
      if (odd.bytes > s_oddAtStart + threads.stacks && s_gameShare)
      {
        // The loader would trip over it
        Say("Back to the game list: closing the program instead\n");
        __nx_applet_exit_mode = 1;
        unlink("Log/state.txt");
        const int f = open(Notice::File(), O_WRONLY | O_CREAT | O_TRUNC, 0666);
        if (f >= 0)
        {
          static const char text[] = "After GameShare the console did not give everything back that the second cabinet had used. "
                                     "Going back to the game list would have crashed, so the program closed instead.\n\n"
                                     "Nothing is lost. What stayed behind is in Log/System.log on the SD card.";
          write(f, text, sizeof(text) - 1);
          close(f);
        }
        return;
      }
      NoteTime();
    }
  }

  void Begin()
  {
    if (s_begun)
      return;                             // started anew, not by the loader
    s_begun = true;
    s_freeThreads = FreeThreads();
    s_freeHandles = FreeHandles();
    s_oddAtStart = LookAtMemory().bytes;

    // The loader looks at what a program left as well, after everything is
    // over. That is about the last program, which may have been another one.
    if (FILE *f = fopen("sdmc:/kaihen/nro-cleanup.txt", "rb"))
    {
      char text[1024];
      const size_t n = fread(text, 1, sizeof(text) - 1, f);
      fclose(f);
      text[n] = 0;
      if (strstr(text, SWITCH_NRO_NAME) && !strstr(text, "result: clean"))
        fprintf(stderr, "The homebrew loader about the last run:\n%s\n", text);
    }
  }

  void GameShareUsed() { s_gameShare = true; }
  void ToGameList() { s_returning = true; }

  void OverTheLoader()
  {
    void *context = nullptr;
    if (SDL_Window *const window = StartAnew::TakeWindow(&context))
    {
      SDL_GL_DeleteContext(static_cast<SDL_GLContext>(context));
      SDL_DestroyWindow(window);
    }
    SDL_Quit();
    if (SwitchRelaunchToMenu())
      ToGameList();
  }

  bool Returning() { return s_returning; }
}

extern "C"
{
  // libounce calls this before the program's constructors
  void userAppInit(void)
  {
    StartAnew::KeepData();
    Handover::NoteStart();
  }

  // libounce calls this first when the program is over. The output of the
  // program is closed by then: what the graphics driver says at its end would be
  // lost.
  void userAppExit(void)
  {
    if (!Handover::Returning())
      return;
    FILE *const f = freopen(LogFiles::kSystem, "a", stderr);
    if (f)
      setvbuf(f, nullptr, _IONBF, 0);
    Handover::s_log = f ? fileno(f) : open(LogFiles::kSystem, O_WRONLY | O_APPEND);
  }

  // --wrap in Makefile.switch2: after the graphics driver and the window, and
  // while the SD card is still there
  void __wrap___nx_win_exit(void)
  {
    __real___nx_win_exit();
    Handover::Check();
    if (Handover::s_log >= 0)
      close(Handover::s_log);
    Handover::s_log = -1;
  }
}

#endif // __SWITCH2__
