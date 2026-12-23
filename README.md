# What the Water Was Told

A single-player horror and detective game set in 1957. A private eye is hired to find a dam
engineer who walked out onto the bed of a drained reservoir, where a town used to be.
No combat. You look, you write down what you know, and somebody on the telephone wants to hear it.

This is the first playable scene, the well house. It takes five to ten minutes.

![What is left of Harken](docs/harken.jpg)

![The well](docs/room.jpg)

## Play

Run `WhatTheWaterWasTold.exe`. It is one file and needs a graphics card with OpenGL 3.3.
Wear headphones. The voices are subtitles only for now.

| | |
|---|---|
| W A S D, mouse | walk, look |
| E or left click | use, next line |
| F | flashlight |
| Tab | notebook |
| Shift | hurry |
| Esc | pause, options |
| F11 | full screen |

## Build

Everything it needs is in `third_party/`. With Visual Studio 2022 and CMake:

```
cmake -S . -B build
cmake --build build --config Release
```

On Linux, install the X11 and OpenGL development packages first. To build the Windows version
from Linux, add `-DCMAKE_TOOLCHAIN_FILE=cmake/mingw.cmake`.

## Test

```
ctest --test-dir build -C Release           # the rules of the case
WhatTheWaterWasTold --autoplay              # plays the whole scene by itself, fails if it cannot finish
WhatTheWaterWasTold --autoplay --shots dir  # the same, with screenshots
```

`--hold-back` gives the other answer on the telephone, `--sound file.wav` records what is heard,
`--windowed --stats` prints frame times.

## How it is put together

| | |
|---|---|
| `src/story.*` | the rules: what is noticed, what it adds up to, what the well has been told. No graphics |
| `src/wellhouse_script.cpp` | every word of the scene |
| `src/wellhouse_world.*` | the place, modelled in code |
| `src/scenery.cpp` | what is left of the town around it, near and far |
| `src/geometry.*` | the tools it is modelled with |
| `src/game.*` | walking, looking, the notebook, the telephone, the menus |
| `src/renderer.*`, `assets/shaders/` | deferred lighting, shadows, fog, wet ground, reflections, film grain |
| `src/audio.*` | every sound, synthesized at start-up |
| `src/autoplay.*` | the player that tests it |

There are no model, texture or sound files. Set `WATER_ASSETS` to the repository folder to edit
shaders without rebuilding.

A new scene needs a script like `wellhouse_script.cpp`, a place like `wellhouse_world.cpp`, and the
events in `Game::events`, which still belong to this scene and will be split out with the second one.

Fonts: Special Elite (Apache 2.0), La Belle Aurore and Crimson Text (SIL OFL). Licences are beside them.
