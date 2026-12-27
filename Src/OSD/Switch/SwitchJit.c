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
 * SwitchJit.c
 *
 * libnx JIT wrapper used by Src/CPU/PowerPC/Jit/JitArm64.cpp. See SwitchJit.h.
 */

#include "SwitchJit.h"
#include <switch.h>
#include <stdio.h>
#include <stdlib.h>
#ifdef __SWITCH2__
#include <kaihen.h>
#endif

static Jit  s_jit;
static bool s_created = false;

// SetProcessMemoryPermission fallback only: the range written while the RX
// view was unmapped, whose instruction cache lines must be invalidated once
// the RX view is mapped again.
static u8 *s_dirty_lo = NULL;
static u8 *s_dirty_hi = NULL;

// First publish error (Switch 2 only); 0 while all is well.
static Result s_publish_rc = 0;

static bool always_mapped(void)
{
  return s_jit.type == JitType_CodeMemory;
}

#ifdef __SWITCH2__
// Ranges of the staging copy changed since the last publish. A block is one
// range plus one small range for each older block that is linked to it.
#define MAX_PENDING_RANGES 256
static KaihenJitRange s_pending[MAX_PENDING_RANGES];
static size_t s_pending_count = 0;

// kaiHEN's persistent alias backend: jitCreate() gives a staging buffer that
// is not the memory behind the RX view.
static bool staged(void)
{
  return s_jit.type == JitType_SetProcessMemoryPermission && s_jit.rw_addr != s_jit.src_addr;
}

static void publish_pending(void)
{
  if (s_pending_count == 0)
    return;

  Result rc = kaihenJitPublishRanges(&s_jit, s_pending, s_pending_count);
  if (R_FAILED(rc))
  {
    // The batched request needs two temporary allocations. Sending the ranges
    // one by one needs none, so try that before giving up.
    const u8 *rw = (const u8 *)jitGetRwAddr(&s_jit);
    u8 *rx = (u8 *)jitGetRxAddr(&s_jit);
    rc = 0;
    for (size_t i = 0; i < s_pending_count && R_SUCCEEDED(rc); i++)
    {
      const KaihenJitRange *r = &s_pending[i];
      rc = kaihenPublishJitAlias(&s_jit, r->offset, rw + r->offset, r->size);
      if (R_SUCCEEDED(rc))
        armICacheInvalidate(rx + r->offset, r->size);
    }
  }
  if (R_FAILED(rc) && R_SUCCEEDED(s_publish_rc))
    s_publish_rc = rc;
  s_pending_count = 0;
}

static void add_pending(size_t offset, size_t size)
{
  // Linking a block to itself patches code inside the range just added. The
  // bytes are read when publishing, so that range already covers the patch.
  for (size_t i = 0; i < s_pending_count; i++)
  {
    const KaihenJitRange *r = &s_pending[i];
    if (offset >= r->offset && offset + size <= r->offset + r->size)
      return;
  }
  if (s_pending_count == MAX_PENDING_RANGES)
    publish_pending();
  s_pending[s_pending_count].offset = offset;
  s_pending[s_pending_count].size = size;
  s_pending_count++;
}
#else
static bool staged(void) { return false; }
#endif

int switch_jit_create(size_t size, SwitchJitInfo *info, unsigned *rc_out)
{
  Result rc = jitCreate(&s_jit, size);
#ifdef __SWITCH2__
  // kaiHEN maps it at an address chosen at random, which something else can
  // take in between: another address then
  for (int tries = 0; R_FAILED(rc) && tries < 4; tries++)
  {
    svcSleepThread(50000000);
    rc = jitCreate(&s_jit, size);
  }
#endif
  if (R_FAILED(rc))
  {
    if (rc_out)
      *rc_out = rc;
    return -1;
  }
  s_created = true;
  s_publish_rc = 0;
#ifdef __SWITCH2__
  s_pending_count = 0;
#endif

  // The code memory is made from heap pages that stay locked to it until
  // jitClose(). Left open, the homebrew loader cannot take its heap back when
  // the .nro exits and the console shows an error (e.g. when returning to the
  // game list). Close it on every exit path.
  static bool s_atexit_registered = false;
  if (!s_atexit_registered)
  {
    atexit(switch_jit_close);
    s_atexit_registered = true;
  }

  // The fallback backend starts out writable with no RX view; map it now so
  // both addresses are valid outside of a write bracket. The staged backend
  // has its RX view already, and nothing worth publishing yet.
  if (!always_mapped() && !staged())
    jitTransitionToExecutable(&s_jit);

  info->rw = jitGetRwAddr(&s_jit);
  info->rx = jitGetRxAddr(&s_jit);
  info->always_mapped = always_mapped() ? 1 : 0;
  info->backend = always_mapped() ? "CodeMemory" : staged() ? "kaiHEN staged" : "SetProcessMemoryPermission";
  return 0;
}

void switch_jit_close(void)
{
  if (!s_created)
    return;
  const Result rc = jitClose(&s_jit);
  if (R_FAILED(rc))
    fprintf(stderr, "JIT code memory: not given back (0x%x)\n", rc);
  s_created = false;
  s_dirty_lo = s_dirty_hi = NULL;
#ifdef __SWITCH2__
  s_pending_count = 0;
#endif
}

int switch_jit_failed(unsigned *rc)
{
  if (rc)
    *rc = s_publish_rc;
  return R_FAILED(s_publish_rc) ? 1 : 0;
}

void switch_jit_begin_write(void)
{
  // CodeMemory keeps both views mapped and switch_jit_sync() keeps them
  // coherent block by block. Calling jitTransitionToExecutable() for it would
  // flush the entire buffer on every compile, so do nothing.
  // The staging copy (Switch 2) is always writable.
  if (s_created && !always_mapped() && !staged())
    jitTransitionToWritable(&s_jit);
}

void switch_jit_end_write(void)
{
  if (!s_created || always_mapped())
    return;
#ifdef __SWITCH2__
  if (staged())
  {
    // Copies the changed ranges into the RX view and invalidates this
    // thread's instruction cache for them.
    publish_pending();
    return;
  }
#endif
  jitTransitionToExecutable(&s_jit);
  if (s_dirty_lo)
  {
    u8 *rx = (u8 *)jitGetRxAddr(&s_jit) + (s_dirty_lo - (u8 *)jitGetRwAddr(&s_jit));
    armICacheInvalidate(rx, (size_t)(s_dirty_hi - s_dirty_lo));
    s_dirty_lo = s_dirty_hi = NULL;
  }
}

void switch_jit_sync(void *rw, void *rx, size_t len)
{
  if (len == 0)
    return;

#ifdef __SWITCH2__
  if (staged())
  {
    add_pending((size_t)((u8 *)rw - (u8 *)jitGetRwAddr(&s_jit)), len);
    return;
  }
#endif

  // Clean the data cache through the view that was written.
  armDCacheFlush(rw, len);

  if (always_mapped())
  {
    // Invalidate the instruction cache through the view that is executed.
    armICacheInvalidate(rx, len);
  }
  else
  {
    // The RX view is unmapped while writing: remember the range for
    // switch_jit_end_write().
    u8 *lo = (u8 *)rw;
    u8 *hi = lo + len;
    if (!s_dirty_lo || lo < s_dirty_lo) s_dirty_lo = lo;
    if (!s_dirty_hi || hi > s_dirty_hi) s_dirty_hi = hi;
  }
}
