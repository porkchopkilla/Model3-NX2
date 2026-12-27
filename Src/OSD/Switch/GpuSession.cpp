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
 * GpuSession.cpp
 *
 * Model3NX2 (December 2026). See GpuSession.h. Belongs to the driver rather than
 * to the program: it stays as it is when the program starts anew (StartAnew.h).
 */

#ifdef __SWITCH2__

#include "GpuSession.h"
#include <algorithm>
#include <mutex>

extern "C"
{
  Result __real_gsvGpuCreateSlotEvent(GsvGpu *gpu, u32 slot, Event *event, bool autoclear);
  Result __real_gsvGpuOpenWorker(GsvGpu *gpu, u32 slot, Event *event);
  void __real_gsvGpuClose(GsvGpu *gpu);
}

namespace
{
  std::mutex s_mutex;
  GsvGpu *s_gpu = nullptr;
  bool s_ready = false;                 // it has its worker
  u64 s_used = 0;                       // slots of the driver
  int s_ours = -1;                      // our slot. It stays ours until the driver closes.
  Event s_event = {};
  bool s_lent = false;

  constexpr u64 Bit(u32 slot) { return slot < 64 ? u64(1) << slot : 0; }
}

namespace GpuSession
{
  Result Borrow(GsvGpu &gpu, u32 &slot, Event *&event)
  {
    std::lock_guard<std::mutex> lock(s_mutex);
    if (!s_gpu || !s_ready || s_lent)
      return MAKERESULT(Module_Libnx, LibnxError_NotInitialized);
    if (s_ours < 0)
    {
      u32 first = 0, last = 0;
      Result rc = gsvGpuGetSlotRange(s_gpu, &first, &last);
      if (R_FAILED(rc))
        return rc;
      last = std::min(last, 63u);
      u32 free = first;
      while (free <= last && (s_used & Bit(free)))
        free++;
      if (free > last)
        return MAKERESULT(Module_Libnx, LibnxError_OutOfMemory);
      rc = __real_gsvGpuCreateSlotEvent(s_gpu, free, &s_event, false);
      if (R_FAILED(rc))
        return rc;
      s_ours = int(free);
    }
    gpu = *s_gpu;
    slot = u32(s_ours);
    event = &s_event;
    s_lent = true;
    return 0;
  }

  void GiveBack()
  {
    std::lock_guard<std::mutex> lock(s_mutex);
    s_lent = false;
  }
}

extern "C"
{
  Result __wrap_gsvGpuCreateSlotEvent(GsvGpu *gpu, u32 slot, Event *event, bool autoclear)
  {
    std::lock_guard<std::mutex> lock(s_mutex);
    if (gpu == s_gpu && s_ours >= 0 && slot == u32(s_ours))
      return MAKERESULT(Module_Libnx, LibnxError_BadInput);
    const Result rc = __real_gsvGpuCreateSlotEvent(gpu, slot, event, autoclear);
    if (R_SUCCEEDED(rc) && (!s_gpu || s_gpu == gpu))
    {
      s_gpu = gpu;
      s_used |= Bit(slot);
    }
    return rc;
  }

  Result __wrap_gsvGpuOpenWorker(GsvGpu *gpu, u32 slot, Event *event)
  {
    std::lock_guard<std::mutex> lock(s_mutex);
    const Result rc = __real_gsvGpuOpenWorker(gpu, slot, event);
    if (R_SUCCEEDED(rc) && (!s_gpu || s_gpu == gpu))
    {
      s_gpu = gpu;
      s_used |= Bit(slot);
      s_ready = true;
    }
    return rc;
  }

  void __wrap_gsvGpuClose(GsvGpu *gpu)
  {
    std::lock_guard<std::mutex> lock(s_mutex);
    if (gpu == s_gpu)
    {
      if (s_ours >= 0)
        eventClose(&s_event);
      s_gpu = nullptr;
      s_ready = s_lent = false;
      s_used = 0;
      s_ours = -1;
    }
    __real_gsvGpuClose(gpu);
  }
}

#endif // __SWITCH2__
