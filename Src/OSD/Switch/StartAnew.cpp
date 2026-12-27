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
 * StartAnew.cpp
 *
 * Model3NX2 (December 2026). See StartAnew.h.
 *
 * Nothing in here may be reset, and nothing may need what is.
 */

#ifdef __SWITCH2__

#include "StartAnew.h"
#include "Handover.h"
#include "ThreadStacks.h"

#include <switch.h>
#include <fcntl.h>
#include <malloc.h>
#include <sys/stat.h>
#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <mutex>
#include <thread>

extern "C"
{
  typedef void (*ProgramCall)(void);

  // From the linker, see Switch2/program-ld.awk. Weak: without them there is
  // only the way over the homebrew loader.
  extern char __program_data_start[] __attribute__((weak, visibility("hidden")));
  extern char __program_data_end[] __attribute__((weak, visibility("hidden")));
  extern char __program_bss_start[] __attribute__((weak, visibility("hidden")));
  extern char __program_bss_end[] __attribute__((weak, visibility("hidden")));
  extern ProgramCall __program_init_start[] __attribute__((weak, visibility("hidden")));
  extern ProgramCall __program_init_end[] __attribute__((weak, visibility("hidden")));

  // Of newer versions of libounce
  u64 heapGetTotalSize(void) __attribute__((weak));
  u64 heapGetFreeSize(void) __attribute__((weak));
}

namespace StartAnew
{
  const char *const kGiveUp = "Log/loader.txt";

  namespace
  {
    char *s_data = nullptr;               // as it was before the program did anything
    bool s_asked = false;
    unsigned s_times = 0;
    SDL_Window *s_window = nullptr;
    void *s_context = nullptr;

    // What the program wants to have done at its end. Its files are compiled to
    // call ProgramAtExit() in place of atexit(): the C library does not know
    // that there may be more than one end.
    constexpr int kMost = 512;
    std::mutex s_mutex;
    ProgramCall s_atExit[kMost];
    int s_atExits = 0;

    size_t DataSize() { return size_t(__program_data_end - __program_data_start); }

    void End()
    {
      for (;;)
      {
        ProgramCall call = nullptr;
        {
          std::lock_guard<std::mutex> lock(s_mutex);
          if (s_atExits == 0)
            return;
          call = s_atExit[--s_atExits];
        }
        call();                           // may ask for more
      }
    }

    void SayThread(const ThreadLeft *thread)
    {
      fprintf(stderr, "Back to the game list: thread %u was left. Made by %u after %u ms, while: %s\n", thread->number, thread->maker, thread->ms, thread->during);
    }

    // For the next start, should this one not get far (RunState.cpp)
    void Note()
    {
      const int f = open("Log/state.txt", O_WRONLY | O_APPEND);
      if (f < 0)
        return;
      char text[80];
      const int n = snprintf(text, sizeof(text), "I %lld s: starting anew in the running program\n", (long long)time(nullptr));
      write(f, text, size_t(n));
      close(f);
    }

    // False if somebody still works with what is about to be reset
    bool Reset()
    {
      const u64 from = armGetSystemTick();
      Note();
      End();
      ThreadStacksEndLeft(SayThread, true);
      const unsigned left = ThreadStacksLeft();
      s_times++;
      const double took = double(armTicksToNs(armGetSystemTick() - from)) / 1e6;
      if (heapGetTotalSize && heapGetFreeSize)
        fprintf(stderr, "Back to the game list: time %u in this run, %u threads left, %u of %u MB in use, %.1f ms\n", s_times, left,
                unsigned((heapGetTotalSize() - heapGetFreeSize()) >> 20), unsigned(heapGetTotalSize() >> 20), took);
      else
        fprintf(stderr, "Back to the game list: time %u in this run, %u threads left, %.1f ms\n", s_times, left, took);
      if (left)
        return false;

      // The logs are looked through at the start, which takes that nobody has
      // them open
      fflush(stdout);
      fflush(stderr);
      close(fileno(stdout));
      close(fileno(stderr));

      memcpy(__program_data_start, s_data, DataSize());
      memset(__program_bss_start, 0, size_t(__program_bss_end - __program_bss_start));
      for (ProgramCall *init = __program_init_start; init < __program_init_end; init++)
        (*init)();
      return true;
    }
  }

  bool Possible()
  {
    struct stat info;
    return s_data && stat(kGiveUp, &info) != 0;
  }

  void Ask(SDL_Window *window, void *glContext)
  {
    s_window = window;
    s_context = glContext;
    s_asked = true;
  }

  bool Asked() { return s_asked; }
  unsigned Times() { return s_times; }

  SDL_Window *TakeWindow(void **glContext)
  {
    SDL_Window *const window = s_window;
    *glContext = s_context;
    s_window = nullptr;
    s_context = nullptr;
    return window;
  }

  // Called before the program's constructors
  void KeepData()
  {
    if (s_data || !__program_data_start || !__program_bss_start || !__program_init_start || !DataSize())
      return;
    s_data = static_cast<char *>(malloc(DataSize()));
    if (s_data)
      memcpy(s_data, __program_data_start, DataSize());
  }
}

extern "C" int ProgramAtExit(ProgramCall call)
{
  std::lock_guard<std::mutex> lock(StartAnew::s_mutex);
  if (StartAnew::s_atExits == StartAnew::kMost)
    return -1;
  StartAnew::s_atExit[StartAnew::s_atExits++] = call;
  return 0;
}

int main(int argc, char **argv)
{
  // So that a thread of the program can be told from one of a library
  ThreadStacksLearn(true);
  std::thread([] {}).join();
  ThreadStacksLearn(false);

  atexit(StartAnew::End);
  for (;;)
  {
    const int result = ProgramMain(argc, argv);
    if (!StartAnew::s_asked)
      return result;
    StartAnew::s_asked = false;
    if (StartAnew::Reset())
      continue;
    // The window goes with the program
    Handover::OverTheLoader();
    return result;
  }
}

#endif // __SWITCH2__
