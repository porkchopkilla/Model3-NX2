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
 * ControllerScreen.h
 *
 * Model3NX2 (December 2026): the console's own screen for choosing
 * controllers, shown when a game starts and from the pause menu. Main thread
 * only. Includes no console headers (see SwitchPlatform.h).
 */

#ifndef INCLUDED_CONTROLLERSCREEN_H
#define INCLUDED_CONTROLLERSCREEN_H

#ifdef __SWITCH2__

struct Game;

namespace ControllerScreen
{
  // How many players can use a controller in this game: 1 or 2
  int PlayersOf(const Game &game);

  // Shows the screen. Backing out of it brings it back until a controller is
  // chosen (for one player if the Joy-Cons are attached to the console); when a game is running already (starting false), only if there is no
  // controller at all. Returns false if there is still none: the screen could
  // not be shown, or the program is being closed. SDL's joysticks must be closed
  // (CSDLInputSystem::StopJoysticks), so they start with the new controllers.
  bool Show(int players, bool starting);
}

#endif // __SWITCH2__
#endif // INCLUDED_CONTROLLERSCREEN_H
