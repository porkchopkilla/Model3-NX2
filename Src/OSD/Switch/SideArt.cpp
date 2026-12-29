/**
 ** Supermodel
 ** A Sega Model 3 Arcade Emulator.
 ** Copyright 2003-2025 The Supermodel Team
 **
 ** This file is part of Supermodel.
 **
 ** Supermodel is free software: you can redistribute it and/or modify it under
 ** the terms of the GNU General Public License as published by the Free
 ** Software Foundation, either version 3 of the License, or (at your option)
 ** any later version.
 **
 ** Supermodel is distributed in the hope that it will be useful, but WITHOUT
 ** ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 ** FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
 ** details.
 **
 ** You should have received a copy of the GNU General Public License along
 ** with Supermodel.  If not, see <http://www.gnu.org/licenses/>.
 **/

/*
 * SideArt.cpp
 *
 * Artwork beside the game. See SideArt.h.
 */

#ifdef __SWITCH2__

#include "SideArt.h"
#include "CoverNames.h"
#include "SwitchPlatform.h"
#include "Graphics/GLSLVersion.h"
#include "Graphics/New3D/GLSLShader.h"
#include "OSD/Logger.h"
#include "Supermodel.h"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <dirent.h>
#include <memory>
#include <sys/stat.h>

#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#include "Pkgs/stb_image.h"

namespace SideArt
{
  using SidePicture::Image;
  using SidePicture::Layout;

  namespace
  {
    // A file that is read when it is needed, and only once
    struct Source
    {
      std::string path;
      Image image;
      bool tried = false;

      const Image &Read(int width, int height)
      {
        if (tried || path.empty())
          return image;
        tried = true;
        int w = 0, h = 0, n = 0;
        // Nothing larger than 8K, which would only take memory from the game
        if (!stbi_info(path.c_str(), &w, &h, &n) || w < 16 || h < 16 || w > 7680 || h > 7680)
        {
          ErrorLog("Side artwork: %s cannot be used (%dx%d).", path.c_str(), w, h);
          return image;
        }
        uint8_t *pixels = stbi_load(path.c_str(), &w, &h, &n, 4);
        if (!pixels)
        {
          ErrorLog("Side artwork: %s cannot be read: %s", path.c_str(), stbi_failure_reason());
          return image;
        }
        image.width = w;
        image.height = h;
        image.pixels.assign(pixels, pixels + size_t(w) * size_t(h) * 4);
        stbi_image_free(pixels);
        SidePicture::Reduce(image, width, height);
        return image;
      }
    };

    std::string s_set, s_parent;
    Source s_bezel, s_cover;

    // What is on the graphics chip now
    bool s_made = false;
    Kind s_kind = Off;
    Layout s_layout;
    GLuint s_textures[2] = {}, s_vao = 0;
    std::unique_ptr<GLSLShader> s_shader;
    GLint s_art = -1, s_corner = -1;    // its uniforms
    bool s_failed = false;              // it did not work: not again for each frame

    std::string Lower(std::string s)
    {
      for (char &c : s)
        c = char(std::tolower((unsigned char)c));
      return s;
    }

    bool IsPicture(const std::string &kind) { return kind == ".png" || kind == ".jpg" || kind == ".jpeg"; }

    // The files of a folder that can be shown: name without its ending, and
    // path in the folder. below: also of the folders in it, after its own.
    std::vector<std::pair<std::string, std::string>> Pictures(const std::string &folder, bool below = false)
    {
      std::vector<std::pair<std::string, std::string>> files;
      std::vector<std::string> folders;
      if (DIR *dir = opendir(folder.c_str()))
      {
        while (const dirent *entry = readdir(dir))
        {
          const std::string file = entry->d_name;
          const size_t dot = file.rfind('.');
          if (file.empty() || file[0] == '.')
            continue;
          struct stat st;
          if (dot != std::string::npos && IsPicture(Lower(file.substr(dot))))
            files.emplace_back(file.substr(0, dot), file);
          else if (below && stat((folder + "/" + file).c_str(), &st) == 0 && S_ISDIR(st.st_mode))
            folders.push_back(file);
        }
        closedir(dir);
      }
      std::sort(files.begin(), files.end());
      std::sort(folders.begin(), folders.end());
      for (const std::string &name : folders)
      {
        for (const auto &file : Pictures(folder + "/" + name))
          files.emplace_back(file.first, name + "/" + file.second);
      }
      return files;
    }

    // "Sega Model 3 - Dirt Devils (Bezel)" -> "Dirt Devils"
    std::string OnlyTitle(std::string name)
    {
      for (const char *word : { "sega model 3", "model 3", "sega model 2", "model 2", "bezel", "overlay" })
      {
        const size_t at = Lower(name).find(word);
        if (at != std::string::npos)
          name.erase(at, std::string(word).size());
      }
      const auto edge = [](char c) { return c == ' ' || c == '-' || c == '_' || c == '.'; };
      while (!name.empty() && edge(name.front()))
        name.erase(name.begin());
      while (!name.empty() && edge(name.back()))
        name.pop_back();
      return name;
    }

    std::string FindFile(const std::string &folder, const std::string &set)
    {
      for (const auto &file : Pictures(folder))
      {
        if (!set.empty() && Lower(file.first) == set)
          return folder + "/" + file.second;
      }
      return "";
    }

    // The one that suits best. A set of bezels can be put there as it is, also
    // in a folder of its own.
    std::string FindBezel(const std::string &folder, const Game &game, const std::map<std::string, Game> &games)
    {
      std::string best, normal;
      int most = 0;
      for (const auto &file : Pictures(folder, true))
      {
        if (Lower(file.first) == "default")
        {
          if (normal.empty())
            normal = folder + "/" + file.second;
          continue;
        }
        const int suits = CoverNames::Suits(OnlyTitle(file.first), game, games);
        if (suits > most)
        {
          most = suits;
          best = folder + "/" + file.second;
        }
      }
      return best.empty() ? normal : best;
    }

    // what: for the log
    SidePicture::Pair Paint(Kind kind, const Layout &layout, std::string &what)
    {
      SidePicture::Pair pair;
      what.clear();
      if (kind == Automatic)
      {
        const Image &bezel = s_bezel.Read(1920, 1080);
        if (!bezel.Empty())
        {
          pair = SidePicture::FromBezel(bezel, layout);
          what = s_bezel.path;
        }
      }
      if (what.empty() && kind != Design)
      {
        const Image &cover = s_cover.Read(810, 1080);
        if (!cover.Empty())
        {
          pair = SidePicture::FromCover(cover, layout, kind != FilledCover);
          what = s_cover.path;
        }
      }
      if (what.empty())
      {
        pair = SidePicture::FromDesign(s_set, s_parent, layout);
        what = "the design for " + s_set;
      }
      return pair;
    }

    bool Make(Kind kind, const Layout &layout)
    {
      const auto began = std::chrono::steady_clock::now();
      std::string what;
      const SidePicture::Pair pair = Paint(kind, layout, what);

      GLint texture = 0, alignment = 4, unpack = 0;
      glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture);
      glGetIntegerv(GL_UNPACK_ALIGNMENT, &alignment);
      glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &unpack);
      glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
      glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
      if (!s_textures[0])
        glGenTextures(2, s_textures);
      for (int side = 0; side < 2; side++)
      {
        const Image &image = side ? pair.right : pair.left;
        glBindTexture(GL_TEXTURE_2D, s_textures[side]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, image.width, image.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, image.pixels.data());
      }
      glBindTexture(GL_TEXTURE_2D, GLuint(texture));
      glPixelStorei(GL_UNPACK_ALIGNMENT, alignment);
      glBindBuffer(GL_PIXEL_UNPACK_BUFFER, GLuint(unpack));

      if (!s_shader)
      {
        const std::string version = Graphics::GLSLVersion::GetPostProcess();
        const std::string vertex = version + R"glsl(
          void main(void)
          {
            gl_Position = vec4(float(gl_VertexID & 1) * 2.0 - 1.0, float(gl_VertexID >> 1) * 2.0 - 1.0, 0.0, 1.0);
          }
          )glsl";
        const std::string fragment = version + R"glsl(
          uniform sampler2D art;
          uniform ivec2 corner;       // where the bar begins on the screen
          out vec4 colour;
          void main(void)
          {
            ivec2 at = ivec2(gl_FragCoord.xy) - corner;
            at.y = textureSize(art, 0).y - 1 - at.y;
            colour = vec4(texelFetch(art, at, 0).rgb, 1.0);
          }
          )glsl";
        s_shader = std::make_unique<GLSLShader>();
        if (!s_shader->LoadShaders(vertex.c_str(), fragment.c_str()))
        {
          ErrorLog("Side artwork: the shader does not work.");
          s_failed = true;
          return false;
        }
        s_art = s_shader->GetUniformLocation("art");
        s_corner = s_shader->GetUniformLocation("corner");
        glGenVertexArrays(1, &s_vao);
      }
      InfoLog("Side artwork: %s, %d and %d pixels wide at %dx%d, %.0f ms", what.c_str(), layout.Left(), layout.Right(), layout.width, layout.height,
              std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count());
      return true;
    }
  }

  void AddSettings(Util::Config::Node *config)
  {
    config->Set(kSetting, int(Automatic), "Play", int(Off), int(KindCount) - 1);
  }

  Kind Get(const Util::Config::Node &config)
  {
    return Kind(std::clamp(config[kSetting].ValueAsDefault<int>(Automatic), int(Off), int(KindCount) - 1));
  }

  bool HasRoom(const Util::Config::Node &config)
  {
    return !config["WideScreen"].ValueAsDefault<bool>(false) && !config["Stretch"].ValueAsDefault<bool>(false);
  }

  void Find(const Util::Config::Node &config, const Game &game, const std::map<std::string, Game> &games)
  {
    s_set = game.name;
    s_parent = game.parent;
    s_bezel = Source();
    s_cover = Source();
    s_made = false;
    const std::string root = SWITCH_SUPERMODEL_ROOT;
    s_bezel.path = FindBezel(root + "/Bezels", game, games);
    s_cover.path = FindFile(root + "/Covers", game.name);
    if (s_cover.path.empty())
      s_cover.path = FindFile(root + "/Covers", game.parent);

    // This takes a moment, and there is time now
    const Kind kind = Get(config);
    if (!HasRoom(config) || kind == Off || kind == Design)
      return;
    if (kind != Automatic || s_bezel.Read(1920, 1080).Empty())
      s_cover.Read(810, 1080);
  }

  bool Prepare(const Util::Config::Node &config, const Layout &layout)
  {
    const Kind kind = Get(config);
    if (kind == Off || s_failed || s_set.empty() || !HasRoom(config) || !layout.HasBars())
      return false;
    if (!s_made || kind != s_kind || !(layout == s_layout))
    {
      s_made = Make(kind, layout);
      s_kind = kind;
      s_layout = layout;
    }
    return s_made;
  }

  void Draw(const Util::Config::Node &config, const Layout &layout)
  {
    if (!Prepare(config, layout))
      return;

    GLint target, program, vao, unit, texture, viewport[4];
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &target);
    glGetIntegerv(GL_CURRENT_PROGRAM, &program);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &unit);
    glGetIntegerv(GL_VIEWPORT, viewport);
    GLboolean mask[4];
    glGetBooleanv(GL_COLOR_WRITEMASK, mask);
    static const GLenum switches[] = { GL_DEPTH_TEST, GL_STENCIL_TEST, GL_SCISSOR_TEST, GL_BLEND, GL_CULL_FACE };
    GLboolean on[5];
    for (int i = 0; i < 5; i++)
    {
      on[i] = glIsEnabled(switches[i]);
      glDisable(switches[i]);
    }
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture);

    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glBindVertexArray(s_vao);
    s_shader->EnableShader();
    glUniform1i(s_art, 0);
    for (int side = 0; side < 2; side++)
    {
      const int x = side ? layout.x + layout.w : 0, width = side ? layout.Right() : layout.Left();
      glViewport(x, 0, width, layout.height);
      glUniform2i(s_corner, x, 0);
      glBindTexture(GL_TEXTURE_2D, s_textures[side]);
      glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }

    glBindTexture(GL_TEXTURE_2D, GLuint(texture));
    glActiveTexture(GLenum(unit));
    glUseProgram(GLuint(program));
    glBindVertexArray(GLuint(vao));
    glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    glColorMask(mask[0], mask[1], mask[2], mask[3]);
    for (int i = 0; i < 5; i++)
    {
      if (on[i])
        glEnable(switches[i]);
    }
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, GLuint(target));
  }

  std::vector<uint8_t> Whole(const Util::Config::Node &config, const Layout &layout)
  {
    std::vector<uint8_t> whole;
    const Kind kind = Get(config);
    if (kind == Off || s_set.empty() || !layout.HasBars())
      return whole;
    const auto began = std::chrono::steady_clock::now();
    std::string what;
    const SidePicture::Pair pair = Paint(kind, layout, what);
    whole.resize(size_t(layout.width) * size_t(layout.height) * 4);
    for (int side = 0; side < 2; side++)
    {
      const Image &image = side ? pair.right : pair.left;
      const size_t left = side ? size_t(layout.x + layout.w) : 0, room = size_t(side ? layout.Right() : layout.Left());
      const size_t width = std::min(room, size_t(image.width)) * 4;
      for (int y = 0; y < std::min(layout.height, image.height); y++)
        std::copy_n(&image.pixels[size_t(y) * size_t(image.width) * 4], width, &whole[(size_t(y) * size_t(layout.width) + left) * 4]);
    }
    InfoLog("Side artwork for the other console: %s, %d and %d pixels wide at %dx%d, %.0f ms", what.c_str(), layout.Left(), layout.Right(),
            layout.width, layout.height, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count());
    return whole;
  }

  void Stop()
  {
    if (s_textures[0])
      glDeleteTextures(2, s_textures);
    if (s_vao)
      glDeleteVertexArrays(1, &s_vao);
    s_textures[0] = s_textures[1] = s_vao = 0;
    if (s_shader)
      s_shader->UnloadShaders();
    s_shader.reset();
    s_bezel = Source();
    s_cover = Source();
    s_set.clear();
    s_made = s_failed = false;
  }
}

#endif // __SWITCH2__
