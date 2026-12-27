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
 * ThreadStacks.c
 *
 * Model3NX2 (December 2026). See ThreadStacks.h.
 */

#ifdef __SWITCH2__

#include "ThreadStacks.h"
#include <switch.h>
#include <errno.h>
#include <setjmp.h>
#include <stdlib.h>
#include <string.h>

#define STACK_SIZE   (1024 * 1024)
#define PAINT        0xA5A5A5A5A5A5A5A5ull
#define KNOWN        64
// libounce keeps a few bytes at the top for itself, and reports the size without them
#define MEASURED     (STACK_SIZE - 0x1000)

struct __pthread_t;                     // begins with the Thread
int __real___syscall_thread_create(struct __pthread_t **thread, void *(*func)(void *), void *arg, void *stack, size_t size);
void *__syscall_thread_join(struct __pthread_t *thread);
Result __real_condvarWaitTimeout(CondVar *c, Mutex *m, u64 timeout);
// RunState.cpp
void RunStateCopy(char *text, size_t size) __attribute__((weak));

typedef struct { void *(*func)(void *); void *arg; ThreadLeft about; } Start;

// One of these threads, on its own stack
typedef struct
{
  const u64 *low;                       // the low end of the stack, or NULL if it is not measured
  Thread *thread;
  ThreadLeft about;
  // The wait it is in
  CondVar *volatile key;
  Mutex *volatile lock;
  volatile u64 sp;
  // The way out of it
  volatile bool leave;
  jmp_buf out;
} Known;

static Mutex s_mutex;
static Known *s_known[KNOWN];           // the living ones
static unsigned s_threads = 0;
static size_t s_deepest = 0;
static u64 s_begin = 0;
static bool s_learn = false;
static u64 s_program = 0;               // where the threads of the program begin, all of them std::thread
static __thread Known *s_own = NULL;

static size_t Used(const u64 *low)
{
  // The thread may be gone already, with its stack
  MemoryInfo info = {0};
  u32 page = 0;
  if (R_FAILED(svcQueryMemory(&info, &page, (u64)low)) || !(info.perm & Perm_R) || info.addr + info.size < (u64)low + MEASURED)
    return 0;
  size_t i = 0;
  while (i < MEASURED / sizeof(u64) && low[i] == PAINT)
    i++;
  return i == 0 || i == MEASURED / sizeof(u64) ? 0 : STACK_SIZE - i * sizeof(u64);
}

// Not inlined: its frame has to lie above what gets painted
static __attribute__((noinline)) void Paint(u64 *low)
{
  u64 *const end = (u64 *)((u64)__builtin_frame_address(0) - 1024);
  if (end <= low || end > low + STACK_SIZE / sizeof(u64))
    return;
  for (volatile u64 *p = low; p < end; p++)
    *p = PAINT;
}

static void *Run(void *arg)
{
  const Start start = *(Start *)arg;
  free(arg);
  Known me;
  memset(&me, 0, sizeof(me));
  me.thread = threadGetSelf();
  me.about = start.about;
  u64 *const low = (u64 *)me.thread->stack_mirror;
  if (low && me.thread->stack_sz >= MEASURED)
  {
    Paint(low);
    me.low = low;
  }
  volatile int slot = -1;
  mutexLock(&s_mutex);
  for (int i = 0; i < KNOWN && slot < 0; i++)
    if (!s_known[i])
      slot = i;
  if (slot >= 0)
    s_known[slot] = &me;
  mutexUnlock(&s_mutex);

  void *volatile result = NULL;
  if (setjmp(me.out) == 0)
  {
    s_own = &me;
    result = start.func(start.arg);
  }
  s_own = NULL;

  const size_t used = me.low ? Used(me.low) : 0;
  mutexLock(&s_mutex);
  if (slot >= 0)
    s_known[slot] = NULL;
  if (used > s_deepest)
    s_deepest = used;
  mutexUnlock(&s_mutex);
  return result;
}

/*
 * What a thread is there for. Mesa names its queues, and a thread of one gets
 * to its queue, which begins with the name, over a few pointers.
 */
static bool ReadWords(u64 at, u64 words[2])
{
  MemoryInfo info = {0};
  u32 page = 0;
  if (!at || (at & 7) || R_FAILED(svcQueryMemory(&info, &page, at)) || info.type == MemType_Unmapped ||
      !(info.perm & Perm_R) || (info.perm & Perm_X) || at + 16 > info.addr + info.size)
    return false;
  memcpy(words, (const void *)at, 16);
  return true;
}

static bool FindName(u64 at, int levels, char name[THREADSTACKS_NAME])
{
  u64 words[2];
  if (!ReadWords(at, words))
    return false;
  const char *const text = (const char *)words;
  int length = 0;
  while (length < 14 && text[length] > ' ' && text[length] <= '~')
    length++;
  if (length >= 2 && (length == 14 || !text[length]))
  {
    memcpy(name, text, length);
    name[length] = 0;
    return true;
  }
  return levels > 0 && (FindName(words[1], levels - 1, name) || FindName(words[0], levels - 1, name));
}

int __wrap___syscall_thread_create(struct __pthread_t **thread, void *(*func)(void *), void *arg, void *stack, size_t size)
{
  if (stack || size)                    // it knows what it wants
    return __real___syscall_thread_create(thread, func, arg, stack, size);
  Start *start = (Start *)calloc(1, sizeof(Start));
  if (start)
  {
    ThreadLeft *const about = &start->about;
    start->func = func;
    start->arg = arg;
    about->code = (u64)func;
    ReadWords((u64)arg, about->words);
    FindName((u64)arg, 4, about->name);
    about->maker = s_own ? s_own->about.number : 0;
    if (s_learn)
      s_program = about->code;
    about->program = about->code == s_program;
    if (RunStateCopy)
      RunStateCopy(about->during, sizeof(about->during));
    const u64 now = armGetSystemTick();
    mutexLock(&s_mutex);
    if (!s_begin)
      s_begin = now;
    about->number = ++s_threads;
    about->ms = (unsigned)(armTicksToNs(now - s_begin) / 1000000);
    mutexUnlock(&s_mutex);
    const int rc = __real___syscall_thread_create(thread, Run, start, NULL, STACK_SIZE);
    if (rc == 0)
      return 0;
    free(start);
  }
  return __real___syscall_thread_create(thread, func, arg, NULL, 0);     // not that much memory left
}

unsigned ThreadStacksDeepest(unsigned *threads)
{
  mutexLock(&s_mutex);
  for (int i = 0; i < KNOWN; i++)
  {
    const size_t used = s_known[i] && s_known[i]->low ? Used(s_known[i]->low) : 0;
    if (used > s_deepest)
      s_deepest = used;
  }
  if (threads)
    *threads = s_threads;
  const unsigned kb = (unsigned)((s_deepest + 1023) / 1024);
  mutexUnlock(&s_mutex);
  return kb;
}

/*
 * Threads that nobody ended. Everything that waits comes through here: mutexes
 * with conditions, semaphores and std::condition_variable.
 */
static __attribute__((noreturn)) void Leave(Known *me, Mutex *m)
{
  me->key = NULL;
  if (mutexIsLockedByCurrentThread(m))
    mutexUnlock(m);
  longjmp(me->out, 1);
}

Result __wrap_condvarWaitTimeout(CondVar *c, Mutex *m, u64 timeout)
{
  Known *const me = s_own;
  if (!me)
    return __real_condvarWaitTimeout(c, m, timeout);
  if (me->leave)
    Leave(me, m);
  me->sp = (u64)__builtin_frame_address(0);
  me->lock = m;
  me->key = c;
  const Result rc = __real_condvarWaitTimeout(c, m, timeout);
  if (me->leave)
    Leave(me, m);
  me->key = NULL;
  return rc;
}

void ThreadStacksLearn(bool learn)
{
  s_learn = learn;
}

unsigned ThreadStacksLeft(void)
{
  unsigned left = 0;
  mutexLock(&s_mutex);
  for (int i = 0; i < KNOWN; i++)
    left += s_known[i] && s_known[i]->about.program;
  mutexUnlock(&s_mutex);
  return left;
}

unsigned ThreadStacksEndLeft(void (*say)(const ThreadLeft *thread), bool program)
{
  unsigned ended = 0;
  for (int i = 0; i < KNOWN; i++)
  {
    mutexLock(&s_mutex);
    Known *const known = s_known[i] && (!program || s_known[i]->about.program) ? s_known[i] : NULL;
    ThreadLeft about = {0};
    Thread *thread = NULL;
    if (known)
    {
      about = known->about;
      thread = known->thread;
      about.waiting = known->key != NULL;
      about.sp = known->sp;
      about.top = (u64)known;
      known->leave = true;
    }
    mutexUnlock(&s_mutex);
    if (!known)
      continue;
    if (say)
      say(&about);                      // while its stack still shows where it was

    // It is on that stack that *known lies. The stack stays until the join.
    bool gone = false;
    Mutex *opened = NULL;
    u32 before = 0;
    for (int tries = 0; tries < 25 && !gone; tries++)
    {
      CondVar *const key = known->key;
      Mutex *const lock = known->lock;
      if (key && lock)
      {
        // What it waits with may be freed memory by now, and mean something
        // else. The system gives it the lock first, so that has to be open.
        const u32 was = __atomic_exchange_n((u32 *)lock, 0, __ATOMIC_SEQ_CST);
        if (was && !opened)
        {
          opened = lock;
          before = was;
        }
        svcSignalProcessWideKey((u32 *)key, -1);
      }
      gone = R_SUCCEEDED(svcWaitSynchronizationSingle(thread->handle, 20000000));
    }
    if (opened && gone)
      __atomic_store_n((u32 *)opened, before, __ATOMIC_SEQ_CST);
    if (!gone)
      continue;
    __syscall_thread_join((struct __pthread_t *)thread);
    ended++;
  }
  return ended;
}

#endif // __SWITCH2__
