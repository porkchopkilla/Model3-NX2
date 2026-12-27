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
 * LentMemory.c
 *
 * Model3NX2 (December 2026): takes the place of libounce's tmemClose() (see
 * --wrap in Makefile.switch2).
 *
 * A program lends memory to a system service for its work (network buffers, the
 * audio renderer) and cannot touch it meanwhile. libounce closes the service
 * and gives the memory back to the heap at once, but the system unlocks it only
 * after the service has cleaned up on its side, a moment later. If something
 * else gets that memory in between, the program crashes. The updater closes the
 * network just when a game is about to load its ROMs, which take a lot of memory.
 *
 * So: wait until the memory is back, and if it does not come back, keep it out
 * of use for good rather than hand it out.
 */

#ifdef __SWITCH2__

#include <switch.h>
#include <stdio.h>
#include <stdlib.h>

#define PATIENCE_MS 1000

static bool IsBack(const void *memory, size_t size)
{
  const u64 end = (u64)memory + size;
  u64 at = (u64)memory;
  while (at < end)
  {
    MemoryInfo info = {0};
    u32 page = 0;
    if (R_FAILED(svcQueryMemory(&info, &page, at)) || (info.perm & Perm_Rw) != Perm_Rw || info.size == 0)
      return false;
    at = info.addr + info.size;
  }
  return true;
}

Result __wrap_tmemClose(TransferMemory *t)
{
  Result rc = 0;
  if (t->map_addr)
    rc = tmemUnmap(t);
  if (R_FAILED(rc))
    return rc;
  rc = tmemCloseHandle(t);
  if (t->src_addr)
  {
    const u64 start = armGetSystemTick();
    bool back = IsBack(t->src_addr, t->size);
    const bool late = !back;
    while (!back && armTicksToNs(armGetSystemTick() - start) < PATIENCE_MS * 1000000ull)
    {
      svcSleepThread(200000);
      back = IsBack(t->src_addr, t->size);
    }
    if (late)
      fprintf(stderr, "Memory lent to the system (%u KB): %s after %.1f ms\n", (unsigned)(t->size / 1024),
              back ? "back" : "not back, and no longer used,", (double)armTicksToNs(armGetSystemTick() - start) / 1e6);
    if (back)
      free(t->src_addr);
  }
  t->src_addr = NULL;
  return rc;
}

#endif // __SWITCH2__
