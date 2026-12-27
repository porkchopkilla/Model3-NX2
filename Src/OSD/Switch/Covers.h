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
 * Covers.h
 *
 * Model3NX2 (December 2026): the game covers for the list, from the folder
 * Covers: <ROM set>.png, .jpg or .jpeg. None come with the program. They are
 * read by a thread of their own, so that the list never waits for the SD card:
 * a small one for each line, and the large one of the game under the cursor.
 *
 * All but the reading is done by the thread that draws, with its OpenGL context.
 */

#ifndef INCLUDED_COVERS_H
#define INCLUDED_COVERS_H

#ifdef __SWITCH2__

#include <GL/glew.h>
#include <string>

namespace Covers
{
  // How wide a small one is for its height. They are cut to this.
  constexpr float kSmallShape = 0.75f;

  struct Picture
  {
    GLuint texture = 0;           // 0: this game has no cover
    int width = 0, height = 0;
    float tint[3] = {};           // its colour, for the look that follows the cover
  };

  // Null until it has been read. Ask for it in each frame in which it is shown.
  const Picture *Small(const std::string &set);
  const Picture *Large(const std::string &set);

  // Once per frame, before those: takes over what has been read
  void Update();
  // Ends the thread and frees everything. The next Small() or Large() starts
  // anew, with what is in the folder then.
  void Stop();
}

#endif // __SWITCH2__
#endif // INCLUDED_COVERS_H
