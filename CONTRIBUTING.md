# Contributing to Model3NX2

Thanks for helping. Logs from other consoles and other games are the most useful thing there is right now.

## Reporting a problem

Open an [issue](https://github.com/porkchopkilla/Model3-NX2/issues) and fill in the form. Drag these three files from
`sdmc:/switch/model3nx2/Log/` into it:

- `Problem.log`: crashes and games that did not start
- `System.log`: everything around the games
- `Supermodel.log`: the games themselves, with their speed every five seconds

They go on from one game to the next, so there is no need to be quick. Say which game it was, whether you played handheld,
in the dock or over GameShare, and what you did just before.

If a game runs well that nobody has reported on yet, that is worth an issue, too.

## Scope

Model3NX2 plays games that you own. Please do not ask for ROMs or link to them. Such issues are closed.

## Changes to the source

- [Build it yourself](README.md#build-it-yourself) says how to build it, and
  [Docs/DEVELOPMENT.md](Docs/DEVELOPMENT.md) where things are.
- Keep a change to one thing, and say what you tried it with on the console.
- Keep the style of the file. Code for the Switch 2 goes between `#ifdef __SWITCH2__` and `#endif`.
- Only write to the SD card, never to the console's own memory.
- What you contribute is under the [GNU General Public License, version 3 or later](LICENSE), like the rest. Name the source
  and the license of anything that you did not write yourself.
- Something wrong in the emulation itself, on a PC as well? Then it belongs to
  [Supermodel](https://github.com/trzy/Supermodel).
