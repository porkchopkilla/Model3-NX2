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
 * GuestCopy.cpp
 *
 * Model3NX2 (December 2026). See GuestCopy.h. This file and the emulator's own
 * objects are linked into one object whose names nobody else sees. So it can
 * define for the second copy what Main.cpp, SwitchPlatform.cpp and others
 * define for the first: its video, its log, its controls. The calls that
 * Audio.cpp makes to SDL end here, too, because the sound goes to the other
 * console and not to a device.
 *
 * It draws without a window, into a frame buffer of its own, and hands out
 * what it has drawn.
 */

#ifdef __SWITCH2__

#include "GuestCopy.h"
#include "CabinetLink.h"
#include "GameButtons.h"
#include "Model2Cabinet.h"
#include "RunState.h"
#include "SwitchAim.h"
#include "SwitchGLDebug.h"
#include "SwitchJit.h"
#include "SwitchPlatform.h"
#include "SwitchProfile.h"

#include "Supermodel.h"
#include "BlockFile.h"
#include "Game.h"
#include "Graphics/Model1Render.h"
#include "Graphics/New3D/New3D.h"
#include "Graphics/Render2D.h"
#include "Graphics/SuperAA.h"
#include "Inputs/Inputs.h"
#include "Model2/Model2.h"
#include "Model3/Model3.h"
#include "OSD/Audio.h"
#include "ROMSet.h"
#include "Sound/MPEG/MpegAudio.h"
#include "Util/NewConfig.h"
#ifdef HAVE_PPC_JIT
#include "CPU/PowerPC/Jit/JitArm64.h"
#include "CPU/PowerPC/ppc.h"
#endif

#include <GL/glew.h>
#include <SDL.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

using Clock = std::chrono::steady_clock;

namespace
{
  GuestSetup s_setup = {};
  std::unique_ptr<Util::Config::Node> s_config;
  std::thread s_thread;
  std::atomic<int> s_state{ GuestIdle };
  std::atomic<int> s_cabinet{ Model2Cabinet::Working };

  // What the first copy asks for
  std::mutex s_askMutex;
  std::condition_variable s_asked;
  bool s_stop = false, s_go = false, s_paused = false, s_haveFile = false;
  std::string s_file;

  double Seconds(Clock::duration d) { return std::chrono::duration<double>(d).count(); }

  void SetState(int state)
  {
    std::lock_guard<std::mutex> lock(s_askMutex);
    s_state = state;
    s_asked.notify_all();
  }
}

/******************************************************************************
 What the emulator expects of its surroundings
******************************************************************************/

static void Log(int level, const char *fmt, va_list list)
{
  if (!s_setup.log)
    return;
  char text[4096];
  vsnprintf(text, sizeof(text), fmt, list);
  s_setup.log(level, text);
}

void DebugLog(const char *fmt, ...)
{
}

void InfoLog(const char *fmt, ...)
{
  va_list list;
  va_start(list, fmt);
  Log(1, fmt, list);
  va_end(list);
}

Result ErrorLog(const char *fmt, ...)
{
  va_list list;
  va_start(list, fmt);
  Log(2, fmt, list);
  va_end(list);
  return Result::FAIL;
}

namespace RunState
{
  // The reports are about the first copy
  const char *volatile doing[WhoCount] = {};
}

// Next to the threads of the first copy (SwitchPlatform.cpp): its PowerPC has
// core 1 to itself, this one's core 5. The sound boards share core 3. Core 4
// had only a little to do, and gets what draws here.
int SwitchCoreForThread(const char *name)
{
  if (name && strcmp(name, "MainBoard") == 0)
    return 5;
  if (name && strncmp(name, "SoundBoard", 10) == 0)
    return 3;
  return 4;
}

void SwitchSetupAudioThread()
{
  // The sound is fetched by a thread of the first copy
}

// GameButtons.cpp serves shooting games as well. None of them can be linked.
namespace SwitchAim
{
  void Center(int) {}
  bool Get(int, float &, float &) { return false; }
  bool MouseInUse(int) { return false; }
  bool MouseButton(int) { return false; }
  void StickPosition(int, float &x, float &y) { x = y = 0.5f; }
}

// The other player is player 1 of this cabinet
namespace SwitchPads
{
  namespace
  {
    std::mutex s_padMutex;
    GuestPad s_pad = {};
    View s_views[kPlayers];
  }

  void Configure(const Setup &) {}

  void Update()
  {
    GuestPad pad;
    {
      std::lock_guard<std::mutex> lock(s_padMutex);
      pad = s_pad;
    }
    View &v = s_views[0];
    const PadLayout::Hold hold = PadLayout::Hold(std::clamp(pad.hold, 0, int(PadLayout::HoldCount) - 1));
    const bool same = v.connected && v.hold == hold;
    const uint64_t before = v.held;
    v.connected = pad.connected;
    v.hold = hold;
    v.held = pad.connected ? pad.held & PadLayout::Buttons(hold) : 0;
    v.down = same ? v.held & ~before : 0;
    v.stickX = pad.connected ? pad.stickX : 0.0f;
    v.stickY = pad.connected ? pad.stickY : 0.0f;
    v.rightX = pad.connected ? pad.rightX : 0.0f;
    v.rightY = pad.connected ? pad.rightY : 0.0f;
  }

  const View &Get(int player) { return s_views[player]; }
}

/******************************************************************************
 Sound: Audio.cpp mixes it and believes that it talks to SDL
******************************************************************************/

namespace
{
  std::recursive_mutex s_soundMutex;
  SDL_AudioSpec s_sound = {};
  bool s_soundOn = false;
  std::atomic<bool> s_silent{ true };         // loading or paused
  std::vector<int16_t> s_block;               // what the callback has made: 44.1 kHz
  size_t s_blockAt = 0;                       // in frames
  int16_t s_before[2] = {}, s_after[2] = {};  // the two frames that the output lies between
  uint32_t s_between = 0;                     // where, in 1/48000 of a frame

  void NextFrame()
  {
    const int channels = s_sound.channels;
    if (s_blockAt * channels >= s_block.size())
    {
      s_block.resize(size_t(s_sound.samples) * channels);
      s_sound.callback(s_sound.userdata, reinterpret_cast<Uint8 *>(s_block.data()), int(s_block.size() * sizeof(int16_t)));
      s_blockAt = 0;
    }
    const int16_t *frame = &s_block[s_blockAt * channels];
    s_blockAt++;
    std::copy(s_after, s_after + 2, s_before);
    s_after[0] = frame[0];
    s_after[1] = channels > 1 ? frame[1] : frame[0];
  }
}

extern "C"
{
  int SDLCALL SDL_InitSubSystem(Uint32) { return 0; }

  int SDLCALL SDL_OpenAudio(SDL_AudioSpec *wanted, SDL_AudioSpec *)
  {
    std::lock_guard<std::recursive_mutex> lock(s_soundMutex);
    s_sound = *wanted;
    s_block.clear();
    s_blockAt = 0;
    return 0;
  }

  void SDLCALL SDL_PauseAudio(int pause)
  {
    std::lock_guard<std::recursive_mutex> lock(s_soundMutex);
    s_soundOn = !pause;
  }

  void SDLCALL SDL_LockAudio() { s_soundMutex.lock(); }
  void SDLCALL SDL_UnlockAudio() { s_soundMutex.unlock(); }

  void SDLCALL SDL_CloseAudio()
  {
    std::lock_guard<std::recursive_mutex> lock(s_soundMutex);
    s_soundOn = false;
  }

  void guest_copy_sound(int16_t *samples, unsigned frames)
  {
    std::lock_guard<std::recursive_mutex> lock(s_soundMutex);
    if (!s_soundOn || !s_sound.callback || s_silent)
    {
      memset(samples, 0, size_t(frames) * 2 * sizeof(int16_t));
      return;
    }
    constexpr uint32_t rate = 48000;
    for (unsigned i = 0; i < frames; i++)
    {
      s_between += uint32_t(s_sound.freq);
      while (s_between >= rate)
      {
        s_between -= rate;
        NextFrame();
      }
      for (int c = 0; c < 2; c++)
        samples[i * 2 + c] = int16_t(s_before[c] + (int32_t(s_after[c]) - s_before[c]) * int64_t(s_between) / int32_t(rate));
    }
  }
}

/******************************************************************************
 Picture
******************************************************************************/

namespace
{
  constexpr int kReads = 3;
  constexpr size_t kPictureSize = size_t(kGuestWidth) * kGuestHeight * 4;

  EGLContext s_context = EGL_NO_CONTEXT;
  EGLSurface s_surface = EGL_NO_SURFACE;
  GLuint s_screen = 0, s_screenColor = 0, s_screenDepth = 0;
  PFNGLBINDFRAMEBUFFERPROC s_bindFramebuffer = nullptr;
  PFNGLDRAWBUFFERPROC s_drawBuffer = nullptr;
  bool s_onScreen = false;

  // Pictures on their way out of the graphics memory
  struct Read { GLuint buffer; GLsync done; } s_reads[kReads] = {};
  int s_nextRead = 0;
  unsigned s_pictures = 0, s_missed = 0, s_brightest = 0;
  double s_readMs = 0.0, s_waitMs = 0.0;
  unsigned s_allPictures = 0;
  GuestPlace s_place = {};

  // Frame buffer 0 is the window everywhere in the emulator. There is none here.
  void GLAPIENTRY BindFramebuffer(GLenum target, GLuint buffer)
  {
    s_bindFramebuffer(target, buffer ? buffer : s_screen);
    if (target != GL_READ_FRAMEBUFFER)
      s_onScreen = buffer == 0;
  }

  void GLAPIENTRY DrawBuffer(GLenum buffer)
  {
    s_drawBuffer(s_onScreen && buffer == GL_BACK ? GL_COLOR_ATTACHMENT0 : buffer);
  }

  template <typename... Values>
  bool Problem(const char *fmt, Values... values)
  {
    ErrorLog(fmt, values...);
    return false;
  }

  bool OpenGL()
  {
    const EGLDisplay display = EGLDisplay(s_setup.display);
    if (!eglBindAPI(EGL_OPENGL_API))
      return Problem("OpenGL for the second console: eglBindAPI %04X", unsigned(eglGetError()));
    const EGLint wanted[] = { EGL_CONFIG_ID, s_setup.configId, EGL_NONE };
    EGLConfig config = nullptr;
    EGLint count = 0;
    if (!eglChooseConfig(display, wanted, &config, 1, &count) || count < 1)
      return Problem("OpenGL for the second console: no configuration %d (%04X)", s_setup.configId, unsigned(eglGetError()));
    // As CreateGLScreen() in Main.cpp
    const bool quads = (*s_config)["QuadRendering"].ValueAsDefault<bool>(false);
    const EGLint version[] = { EGL_CONTEXT_MAJOR_VERSION, 4, EGL_CONTEXT_MINOR_VERSION, quads ? 5 : 1,
                               EGL_CONTEXT_OPENGL_PROFILE_MASK, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT, EGL_NONE };
    s_context = eglCreateContext(display, config, EGL_NO_CONTEXT, version);
    if (s_context == EGL_NO_CONTEXT)
      return Problem("OpenGL for the second console: no context (%04X)", unsigned(eglGetError()));
    if (!eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, s_context))
    {
      // A driver that insists on a surface gets a small one
      const EGLint small[] = { EGL_WIDTH, 16, EGL_HEIGHT, 16, EGL_NONE };
      s_surface = eglCreatePbufferSurface(display, config, small);
      if (s_surface == EGL_NO_SURFACE || !eglMakeCurrent(display, s_surface, s_surface, s_context))
        return Problem("OpenGL for the second console: the context cannot be used (%04X)", unsigned(eglGetError()));
    }
    if (glewInit() != GLEW_OK || !glGetString(GL_VERSION))
      return Problem("OpenGL for the second console: no functions");
    InfoLog("OpenGL: %s, %s", (const char *)glGetString(GL_VERSION), s_surface == EGL_NO_SURFACE ? "without a surface" : "with a small surface");

    glGenTextures(1, &s_screenColor);
    glBindTexture(GL_TEXTURE_2D, s_screenColor);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, kGuestWidth, kGuestHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glBindTexture(GL_TEXTURE_2D, 0);
    glGenRenderbuffers(1, &s_screenDepth);
    glBindRenderbuffer(GL_RENDERBUFFER, s_screenDepth);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, kGuestWidth, kGuestHeight);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    glGenFramebuffers(1, &s_screen);
    s_bindFramebuffer = glad_glBindFramebuffer;
    s_drawBuffer = glad_glDrawBuffer;
    glad_glBindFramebuffer = BindFramebuffer;
    glad_glDrawBuffer = DrawBuffer;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s_screenColor, 0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, s_screenDepth);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
      return Problem("OpenGL for the second console: no frame buffer");
    for (Read &read : s_reads)
    {
      glGenBuffers(1, &read.buffer);
      glBindBuffer(GL_PIXEL_PACK_BUFFER, read.buffer);
      glBufferData(GL_PIXEL_PACK_BUFFER, GLsizeiptr(kPictureSize), nullptr, GL_STREAM_READ);
    }
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    SWITCH_GL_CHECK("second console: frame buffer");
    return true;
  }

  void CloseGL()
  {
    if (s_context == EGL_NO_CONTEXT)
      return;
    const EGLDisplay display = EGLDisplay(s_setup.display);
    if (s_screen)
    {
      for (Read &read : s_reads)
      {
        if (read.done)
          glDeleteSync(read.done);
        glDeleteBuffers(1, &read.buffer);
        read = Read();
      }
      s_bindFramebuffer(GL_FRAMEBUFFER, 0);
      glDeleteFramebuffers(1, &s_screen);
      glDeleteTextures(1, &s_screenColor);
      glDeleteRenderbuffers(1, &s_screenDepth);
      s_screen = 0;
      glFinish();
    }
    eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    if (s_surface != EGL_NO_SURFACE)
      eglDestroySurface(display, s_surface);
    eglDestroyContext(display, s_context);
    s_surface = EGL_NO_SURFACE;
    s_context = EGL_NO_CONTEXT;
    eglReleaseThread();
  }

  void SetGeometry(const Util::Config::Node &config)
  {
    const bool wide = config["WideScreen"].ValueAsDefault<bool>(false);
    s_place = PlaceOfGuest(config["Stretch"].ValueAsDefault<bool>(false), wide);
    const GuestPlace &g = s_place;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, kGuestWidth, kGuestHeight);
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClearDepth(1.0);
    glDepthFunc(GL_LESS);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_SCISSOR_TEST);
    if (wide)
      glScissor(0, g.edge, kGuestWidth, kGuestHeight - g.edge * 2);
    else
      glScissor(g.x + g.edge, g.y + g.edge, g.w - g.edge * 2, g.h - g.edge * 2);
  }

  // The brightest of a few dots, so that the log tells a black picture
  unsigned Brightest(const uint8_t *pixels)
  {
    unsigned most = 0;
    for (unsigned y = 40; y < kGuestHeight; y += 80)
    {
      for (unsigned x = 20; x < s_place.width; x += 40)
      {
        const uint8_t *p = pixels + (size_t(y) * s_place.width + x) * 4;
        most = std::max(most, std::max(unsigned(p[0]), std::max(unsigned(p[1]), unsigned(p[2]))));
      }
    }
    return most;
  }

  // Hands out the pictures that have arrived, the newest one last
  void TakePictures(GLuint64 patience)
  {
    for (int i = 0; i < kReads; i++)
    {
      Read &read = s_reads[(s_nextRead + i) % kReads];        // the oldest first
      if (!read.done)
        continue;
      const auto from = Clock::now();
      const bool last = i == kReads - 1;
      const GLenum there = glClientWaitSync(read.done, GL_SYNC_FLUSH_COMMANDS_BIT, last ? patience : 0);
      s_waitMs += Seconds(Clock::now() - from) * 1000.0;
      if (there == GL_TIMEOUT_EXPIRED)
        return;
      glDeleteSync(read.done);
      read.done = nullptr;
      if (there == GL_WAIT_FAILED)
        continue;
      const auto copy = Clock::now();
      glBindBuffer(GL_PIXEL_PACK_BUFFER, read.buffer);
      if (const void *pixels = glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, GLsizeiptr(s_place.width) * kGuestHeight * 4, GL_MAP_READ_BIT))
      {
        s_brightest = std::max(s_brightest, Brightest(static_cast<const uint8_t *>(pixels)));
        s_setup.picture(static_cast<const uint8_t *>(pixels), s_place.from, s_place.width);
        glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
        s_pictures++;
        if (s_allPictures++ == 0)
          InfoLog("The first picture has been read back");
      }
      glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
      s_readMs += Seconds(Clock::now() - copy) * 1000.0;
    }
  }
}

bool BeginFrameVideo()
{
  return true;
}

// The game's processor still works on the next frame when this one is drawn,
// so a few milliseconds of waiting here cost nothing, and the picture arrives
// one frame earlier.
void EndFrameVideo()
{
  SWITCH_GL_CHECK("second console: end of frame");
  Read &read = s_reads[s_nextRead];
  if (read.done)
  {
    s_missed++;               // three pictures behind: this one is left out
    TakePictures(0);
    return;
  }
  glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
  glReadBuffer(GL_COLOR_ATTACHMENT0);
  glBindBuffer(GL_PIXEL_PACK_BUFFER, read.buffer);
  glPixelStorei(GL_PACK_ALIGNMENT, 4);
  glPixelStorei(GL_PACK_ROW_LENGTH, 0);
  glReadPixels(GLint(s_place.from), 0, GLsizei(s_place.width), kGuestHeight, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
  glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
  read.done = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
  s_nextRead = (s_nextRead + 1) % kReads;
  TakePictures(6000000);
  SWITCH_GL_CHECK("second console: reading the picture");
}

/******************************************************************************
 The cabinet
******************************************************************************/

namespace
{
  // As LoadNVRAM() in Main.cpp
  void LoadCabinet(IEmulator *emulator, const std::string &file)
  {
    if (emulator->GetGame().platform == Game::PLATFORM_MODEL2 && !std::ifstream(file))
    {
      InfoLog("No cabinet settings yet: the game makes its own");
      return;
    }
    CBlockFile nvram;
    int32_t version = -1;
    if (Result::OKAY != nvram.Load(file) || Result::OKAY != nvram.FindBlock("Supermodel NVRAM State") ||
        nvram.Read(&version, sizeof(version)) != sizeof(version) || version != 0)
    {
      ErrorLog("The settings of the second cabinet were not found in '%s'. The two may not link up.", file.c_str());
      return;
    }
    emulator->LoadNVRAM(&nvram);
    nvram.Close();
    InfoLog("Cabinet settings read from '%s'", file.c_str());
  }

  // As SaveNVRAM() there. A Model 3 cabinet gets its settings anew every time.
  void SaveCabinet(IEmulator *emulator, const std::string &file)
  {
    CBlockFile nvram;
    if (Result::OKAY != nvram.Create(file, "Supermodel NVRAM State", "Supermodel Version " SUPERMODEL_VERSION))
    {
      ErrorLog("The settings of the second cabinet could not be written to '%s'", file.c_str());
      return;
    }
    const int32_t version = 0;
    nvram.Write(&version, sizeof(version));
    nvram.Write(emulator->GetGame().name);
    emulator->SaveNVRAM(&nvram);
    nvram.Close();
    InfoLog("Cabinet settings written to '%s'", file.c_str());
  }

  // True: go on. False: the copy is to end.
  bool WaitFor(bool &what)
  {
    std::unique_lock<std::mutex> lock(s_askMutex);
    s_asked.wait(lock, [&] { return s_stop || what; });
    return !s_stop;
  }

  void Report(double seconds, unsigned frames)
  {
    InfoLog("FPS: %.1f; waited for the first console %.1f ms per frame; pictures %u, left out %u, waiting %.1f ms, copying %.1f ms, brightest dot %u",
            frames / seconds, frames ? s_setup.link->TakeWaited(1) / frames : 0.0f, s_pictures, s_missed,
            s_pictures ? s_waitMs / s_pictures : 0.0, s_pictures ? s_readMs / s_pictures : 0.0, s_brightest);
    s_pictures = s_missed = s_brightest = 0;
    s_waitMs = s_readMs = 0.0;
    SwitchProfile::Report();
  }

  // Where the time goes, in ms per frame
  class Times
  {
  public:
    explicit Times(IEmulator *emulator)
      : m_model2(dynamic_cast<CModel2 *>(emulator)),
        m_model3(dynamic_cast<CModel3 *>(emulator))
    {
    }

    void Add()
    {
      const bool two = m_model2 != nullptr;
      const CModel2::Timings none, &t2 = two ? m_model2->GetTimings() : none;
      const FrameTimings t3 = m_model3 ? m_model3->GetTimings() : FrameTimings();
      const float now[kParts] = { two ? t2.board : float(t3.ppcTicks), two ? t2.render : float(t3.renderTicks), t2.sound, t2.wait };
      for (int i = 0; i < kParts; i++)
      {
        m_all[i] += now[i];
        m_most[i] = std::max(m_most[i], now[i]);
      }
    }

    void Report(unsigned frames)
    {
      if (!frames)
        return;
      if (m_model2)
        InfoLog("Time per frame (ms): main board %.1f (max %.1f), render %.1f (max %.1f), sound %.1f, waiting for the board %.1f",
                m_all[0] / frames, m_most[0], m_all[1] / frames, m_most[1], m_all[2] / frames, m_all[3] / frames);
      else
        InfoLog("Time per frame (ms): PowerPC %.1f (max %.0f), render %.1f (max %.0f)", m_all[0] / frames, m_most[0], m_all[1] / frames, m_most[1]);
      Forget();
      std::fill(std::begin(m_most), std::end(m_most), 0.0f);
    }

    void Forget() { std::fill(std::begin(m_all), std::end(m_all), 0.0); }

  private:
    static constexpr int kParts = 4;
    CModel2 *const m_model2;
    CModel3 *const m_model3;
    double m_all[kParts] = {};
    float m_most[kParts] = {};
  };

  void Play(IEmulator *emulator, Model2Cabinet *cabinet, CInputs *inputs, const Game &game)
  {
    const double frame = 1.0 / std::clamp(double(std::abs((*s_config)["RefreshRate"].ValueAsDefault<float>(60.0f))), 30.0, 120.0);
    const auto period = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(frame));
    auto next = Clock::now(), reported = next;
    unsigned frames = 0;
    Times times(emulator);
    for (;;)
    {
      {
        std::unique_lock<std::mutex> lock(s_askMutex);
        if (s_paused && !s_stop)
        {
          lock.unlock();
          emulator->PauseThreads();
          lock.lock();
          s_asked.wait(lock, [] { return s_stop || !s_paused; });
          if (!s_stop)
          {
            lock.unlock();
            emulator->ResumeThreads();
            lock.lock();
          }
          SwitchProfile::FrameGap();
          next = reported = Clock::now();
          frames = 0;
          times.Forget();
        }
        if (s_stop)
          break;
      }
      SwitchPads::Update();
      GameButtons::Apply(game, inputs);
      emulator->RunFrame();
      frames++;
      times.Add();
      if (cabinet)
      {
        if (cabinet->Frame())
        {
          emulator->PauseThreads();
          emulator->Reset();
          emulator->ResumeThreads();
        }
        s_cabinet = cabinet->GetState();
      }

      // Linked, the first console sets the speed. Before that this one keeps
      // it by itself.
      auto now = Clock::now();
      if (!s_setup.link->Together())
      {
        next += period;
        if (next > now)
          std::this_thread::sleep_until(next);
        else if (now - next > period * 4)
          next = now;
      }
      else
        next = now;

      now = Clock::now();
      if (now - reported >= std::chrono::seconds(10))
      {
        times.Report(frames);
        Report(Seconds(now - reported), frames);
        reported = now;
        frames = 0;
      }
    }
    emulator->PauseThreads();
  }

  // Returns false if something is wrong. The log says what.
  bool Run()
  {
    Util::Config::Node &config = *s_config;
    const Game &game = *static_cast<const Game *>(s_setup.game);
    if (!OpenGL())
      return false;

    CModel2 *const model2 = game.platform == Game::PLATFORM_MODEL2 ? new CModel2(config) : nullptr;
    std::unique_ptr<IEmulator> emulator(model2 ? static_cast<IEmulator *>(model2) : new CModel3(config));
    const ROMSet &roms = *static_cast<const ROMSet *>(s_setup.roms);
    if (Result::OKAY != emulator->Init() || Result::OKAY != emulator->LoadGame(game, roms))
      return false;
    const Game own = emulator->GetGame();
    SetState(GuestReady);                 // the ROMs are not needed any longer
    MpegDec::LoadCustomTracks(s_setup.music, own);

    if (!WaitFor(s_haveFile))
      return true;
    LoadCabinet(emulator.get(), s_file);
    std::unique_ptr<Model2Cabinet> cabinet;
    if (model2)
    {
      cabinet.reset(new Model2Cabinet(model2, 1));
      cabinet->Start();
      s_cabinet = cabinet->GetState();
    }

    SetAudioType(own.audio);
    if (Result::OKAY != OpenAudio(config))
      return false;
    CInputs inputs(nullptr);              // nothing is read but SwitchPads
    GameButtons::Configure(config, GameButtons::GroupOf(own));
    emulator->AttachInputs(&inputs);

    const float refresh = std::max(std::abs(config["RefreshRate"].ValueAsDefault<float>(60.0f)), 30.0f);
    SwitchProfile::ConfigureScale(100, 1000.0f / refresh, kGuestHeight);
    // (The Model 2 games' few polygons are drawn at the full 720p)
    const float scale3D = model2 ? 1.0f : s_setup.scale3D;
    if (scale3D < 1.0f)
      SwitchProfile::FixScale(scale3D);
    SwitchProfile::scale3D = scale3D;

    SetGeometry(config);
    const GuestPlace &g = s_place;
    bool fine = false;
    {
      SuperAA superAA(1, CRTcolor(config["CRTcolors"].ValueAsDefault<int>(0)), 1.0f, 1);
      superAA.Init(kGuestWidth, kGuestHeight);
      // As CreateRender2D() and CreateRender3D() in Main.cpp
      std::unique_ptr<IRender2D> render2D(model2 ? static_cast<IRender2D *>(new CModel1Render()) : new CRender2D(config));
      std::unique_ptr<New3D::CNew3D> render3D(model2 ? nullptr : new New3D::CNew3D(config, own.name));
      const UpscaleMode upscale = UpscaleMode(config["UpscaleMode"].ValueAsDefault<int>(2));
      fine = Result::OKAY == render2D->Init(g.x, g.y, g.w, g.h, kGuestWidth, kGuestHeight, superAA.GetTargetID(), upscale) &&
             (!render3D || Result::OKAY == render3D->Init(g.x, g.y, g.w, g.h, kGuestWidth, kGuestHeight, superAA.GetTargetID()));
      if (fine)
      {
        emulator->AttachRenderers(render2D.get(), render3D.get(), &superAA);
        InfoLog("Ready: %ux%u at %u,%u in 1280x720, 3D at %.0f%%", g.w, g.h, g.x, g.y, scale3D * 100.0f);
        if (WaitFor(s_go))
        {
          emulator->Reset();
          SetState(GuestRunning);
          {
            std::lock_guard<std::mutex> lock(s_askMutex);
            s_silent = s_paused;
          }
          Play(emulator.get(), cabinet.get(), &inputs, own);
          s_silent = true;
          if (cabinet)
          {
            cabinet->Report();
            SaveCabinet(emulator.get(), s_file);
          }
        }
      }
      cabinet.reset();
      emulator.reset();                   // its threads, before what they use
      CloseAudio();
    }
    return fine;
  }

  void Main()
  {
    SwitchDrawingThread(SwitchCoreForThread("Guest"));
    bool fine = false;
    try
    {
      fine = Run();
    }
    catch (const std::exception &problem)
    {
      ErrorLog("%s", problem.what());
    }
    s_silent = true;
    CloseGL();
    s_setup.link->Leave(1);               // the first one is not to wait
    SetState(fine ? GuestStopped : GuestFailed);
  }
}

extern "C"
{
  const char *guest_copy_prepare()
  {
#ifdef HAVE_PPC_JIT
    ppc_set_jit_enabled(true);
    if (!JitArm64::get().init())
      return "kaiHEN gave no memory for the second recompiler";
#endif
    return nullptr;
  }

  bool guest_copy_start(const GuestSetup *setup)
  {
    if (s_thread.joinable())
      return false;
    s_setup = *setup;
    s_config.reset(new Util::Config::Node(*static_cast<const Util::Config::Node *>(setup->config)));
    CabinetLink::Use(setup->link, 1);

    // A cabinet of its own at 720p
    Util::Config::Node &config = *s_config;
    config.Set("XResolution", int(kGuestWidth));
    config.Set("YResolution", int(kGuestHeight));
    config.Set("Supersampling", 1);
    config.Set("RenderScale", 100);
    config.Set("New3DEngine", true);
    config.Set("NbSoundChannels", 2);
    config.Set("Network", true);
    config.Set("SimulateNet", true);
    config.Set("MultiThreaded", true);
    config.Set("GPUMultiThreaded", true);
#ifdef HAVE_PPC_JIT
    // As main() in Main.cpp
    ppc_set_jit_enabled(config["PowerPCJit"].ValueAsDefault<bool>(true));
    ppc_set_jit_native_fp(config["JitNativeFP"].ValueAsDefault<bool>(true));
    ppc_set_jit_inline_dec(config["JitInlineDEC"].ValueAsDefault<bool>(true));
    ppc_set_jit_chain_indirect(config["JitChainIndirect"].ValueAsDefault<bool>(true));
#endif
    s_stop = s_go = s_paused = s_haveFile = false;
    s_cabinet = Model2Cabinet::Working;
    s_state = GuestLoading;
    s_thread = std::thread(Main);
    return true;
  }

  bool guest_copy_loaded()
  {
    std::unique_lock<std::mutex> lock(s_askMutex);
    s_asked.wait(lock, [] { return s_state != GuestLoading; });
    return s_state == GuestReady;
  }

  void guest_copy_nvram(const char *file)
  {
    std::lock_guard<std::mutex> lock(s_askMutex);
    s_file = file;
    s_haveFile = true;
    s_asked.notify_all();
  }

  void guest_copy_go()
  {
    std::lock_guard<std::mutex> lock(s_askMutex);
    s_go = true;
    s_asked.notify_all();
  }

  void guest_copy_pause(bool paused)
  {
    std::lock_guard<std::mutex> lock(s_askMutex);
    if (s_paused == paused)
      return;
    s_paused = paused;
    if (s_state == GuestRunning)
      s_silent = paused;
    s_asked.notify_all();
  }

  void guest_copy_pad(const GuestPad *pad)
  {
    std::lock_guard<std::mutex> lock(SwitchPads::s_padMutex);
    SwitchPads::s_pad = *pad;
  }

  int guest_copy_state()
  {
    return s_state;
  }

  int guest_copy_cabinet()
  {
    return s_cabinet;
  }

  void guest_copy_stop()
  {
    {
      std::lock_guard<std::mutex> lock(s_askMutex);
      s_stop = true;
      s_asked.notify_all();
    }
    if (s_thread.joinable())
      s_thread.join();
    CabinetLink::Use(nullptr, 0);
#ifdef HAVE_PPC_JIT
    switch_jit_close();
#endif
    s_config.reset();
  }
}

#endif // __SWITCH2__
