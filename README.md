# What the Water Was Told

A single-player horror and detective game set in 1957. A private eye is hired to find a dam
engineer who walked out onto the bed of a drained reservoir, where a town used to be.
No combat. You look, you write down what you know, and somebody on the telephone wants to hear it.

It can be played from the first telephone call to the end, in about an hour, and there are three ends.
In the office the telephone rings and
Walt Dunning takes the case. At the diner in New Harken three people tell him nobody is missing. At the
gatehouse on the dam he goes through the missing man's desk. In the well house he finds out what kind of
case it is. On Main Street, or what the water left of it, he is not the only one standing around. In the
schoolroom somebody is waiting for him, and the water comes back. In the meetinghouse there is a bell that
brings it and sends it away again, and a chest that only opens when it is there. At the Hale place there is
a fire lit, supper on the table, and a child's box that opens for the right three numbers. Then he goes back
down to the well, and this time it wants to hear something only he can tell it.

![The office](docs/office.jpg)

![The diner](docs/diner.jpg)

![The gatehouse](docs/gatehouse.jpg)

![What is left of Harken](docs/harken.jpg)

![The well](docs/room.jpg)

![Main Street](docs/street.jpg)

![The schoolroom](docs/school.jpg)

![The schoolroom, with the lake in it](docs/lesson.jpg)

![The meetinghouse](docs/meetinghouse.jpg)

![The meetinghouse, with the lake in it](docs/meeting.jpg)

![The Hale place](docs/hale.jpg)

![The telling](docs/telling.jpg)

## Play

Run `WhatTheWaterWasTold.exe`. It is one file and needs a graphics card with OpenGL 3.3.
Wear headphones. Everybody speaks, and there are subtitles.

| | |
|---|---|
| W A S D, mouse | walk, look |
| E or left click | use, next line |
| F | flashlight |
| Tab | notebook |
| Q, in the notebook | the pages before |
| R, over handwriting | the same in plain letters |
| Shift | hurry |
| Esc | pause, options |
| F11 | full screen |

Your place is kept at the beginning of every scene, and "Continue" on the title goes on from there.
It is in `progress.txt`, beside `settings.ini`, in `%APPDATA%\WhatTheWaterWasTold`
(on Linux in `~/.config/what-the-water-was-told`).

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
WhatTheWaterWasTold --autoplay              # plays every scene by itself, fails if it cannot finish
WhatTheWaterWasTold --autoplay --shots dir  # the same, with screenshots
```

`--scene 2` plays only the second scene, `--hold-back` gives the other answers on the telephone,
`--answer told`, `kept` or `false` is what it says to the well at the end, `--scene 10` plays only what comes of that.
When it plays all of them it also leaves the game twice on the way and goes on with "Continue".
`--only inside,porch` takes only the pictures with those names, `--sound file.wav` records what is heard, `--windowed --stats` prints frame times.

`--scene 5 --shots dir --from 0,1.7,12,0,1.2,0` takes a picture from anywhere, eye first and then what it looks at. It can be given
many times over; with `--only from` nothing else is taken. `--at yard` takes them when the scene gets to that picture, `--after 60`
after so many seconds.

```
WhatTheWaterWasTold --edges dir             # walks up to everything that stops him, in every place
WhatTheWaterWasTold --edges dir --room street
```

This says where he is stopped by nothing that can be seen, and draws a map of each place: green is where he can go, grey is what
stands there, red is where he is stopped and nothing is in front of him. What is left red is where a scene ends when he walks on,
and people and chairs, which move and are not on the map.

The player that tests it can also misbehave, and the run fails if the game cannot be finished afterwards:
`--twice` plays the story, goes back to the title and plays it again; `--impatient` presses E the moment a line can be skipped;
`--scene 6 --interrupt 421` walks out of the sixth scene after 421 seconds, through the menu, and then plays it from its start
(`--then 9` plays the ninth instead); `--monkey 7 --monkey-for 150` presses keys at random from seed 7 for 150 seconds before it walks out;
`--scene 4 --onward` goes on from the fourth scene to the end, as somebody does who picked it from the menu;
`--hold-back-at 5` holds back on some telephones only (1 the well house, 2 the post office, 4 the meetinghouse, added up).
A scene that keeps anything in a place it shares with another has to put it back in its `enter()`: these runs are how that is checked.

## How it is put together

| | |
|---|---|
| `src/story.*` | the rules: what is noticed, what it adds up to, what the well has been told. No graphics |
| `src/*_script.cpp` | every word of each scene |
| `src/progress.*` | how far somebody has come, and the pages of the notebook behind him, kept in a file |
| `src/place.*` | what a place is: geometry, things to look at, where you can walk, its light |
| `src/office_world.*`, `src/diner_world.*`, `src/gatehouse_world.*`, `src/wellhouse_world.*`, `src/street_world.*`, `src/school_world.*`, `src/meeting_world.*`, `src/hale_world.*`, `src/kitchen_world.*` | the places, modelled in code. The school and the meetinghouse are there twice: as ruins, and as they were |
| `src/furniture.*`, `src/clutter.*`, `src/household.*` | what more than one place has: chairs, telephones, trees, coats; ashtrays, crates, peeling paint, rags; what a house has in it, new or after thirty years in a lake |
| `src/barriers.*` | what ends the ground he can walk on: walls, fences, hedges, gates, fallen trees. The same call builds it and stops him |
| `src/edges.*` | the check that nothing else stops him |
| `src/car.cpp` | his Ford |
| `assets/prints/`, `tools/prints/` | newspapers, maps, notices, signs: drawn by a script ([how](tools/prints/README.md)) |
| `src/lightfield.*`, `assets/light/` | the light in the rooms, worked out beforehand (see below) |
| `src/valley.*` | the valley every outdoor scene stands in: hills, woods, the lake bed, the dam, the town on the ridge |
| `src/scenery.cpp`, `src/ruins.*` | what is left of the town, near and far |
| `tools/people/`, `assets/people/` | everybody in it, made in Blender by scripts ([how](tools/people/README.md)), and what comes out |
| `src/figure.*`, `src/told.*` | those people in the game: they stand, breathe, blink, look and talk |
| `src/geometry.*` | the tools they are modelled with |
| `src/chapter.h` | what a scene is: a place, its words, and what happens there |
| `src/office.*`, `src/diner.*`, `src/gatehouse.*`, `src/wellhouse.*`, `src/postoffice.*`, `src/school.*`, `src/meetinghouse.*`, `src/hale.*`, `src/telling.*` | what happens in each scene |
| `src/endings.*` | the three ways it ends |
| `src/keepsakes.*` | the four things with her in them, blurred until he knows her name |
| `src/game.*` | what scenes share: walking, looking, talking, the notebook, the menus |
| `src/renderer.*`, `assets/shaders/` | deferred lighting, shadows, fog, wet ground, reflections, stains, film grain |
| `assets/surfaces/`, `tools/surfaces/` | wood, stone, plaster, rust, mud: made from photographs ([how](tools/surfaces/README.md)) |
| `src/audio.*`, `assets/sounds/` | every sound: built at start-up from short recordings (steps, doors, keys, paper, cloth, water) and synthesis, then mixed |
| `assets/voices/`, `tools/voices/` | every spoken line, and how to record a new one ([how](tools/voices/README.md)) |
| `src/autoplay.*` | the player that tests it |

Apart from the people, the surfaces, the prints, the light, the voices and the short recordings under the sound effects there are no model, texture or sound files. Set `WATER_ASSETS` to the repository folder to edit
shaders without rebuilding.

A new scene needs a script (`SceneScript`), a place (`Place`) and a `Chapter` that says what happens.
`src/office.*` is the shorter one to start from.

## Light in the rooms

The office, the diner, the gatehouse, the Hale place, the kitchen, and the schoolroom and meetinghouse when the lake is in them,
are lit by their lamps, and by everything their lamps shine on. That takes minutes to work out, so it is done once and kept in `assets/light/`, a value for every
point of the room. Dirt is laid on at the same time, where it gathers: a place says where in `lay()`.
After changing the shape or color of anything in one of them, work it out again:

```
cd path/to/repository
WATER_ASSETS=. build/WhatTheWaterWasTold --light assets/light                # all of them, 512 rays from each point
WATER_ASSETS=. build/WhatTheWaterWasTold --light assets/light --room diner --rays 40   # one of them, for a quick look
```

If the file does not fit the room, the game says so when it starts and works out a rough one itself.

What ran down a wall, soaked through a ceiling or came off with the paint is not in there: a place asks for it with `stain()`,
and it can be moved without working out the light again.

## Speed

The game asks the graphics card how long each picture took. When that is longer than a sixtieth of a second for a while, it draws
at a slightly smaller size and scales up; when there is time to spare, it goes back. `--stats` prints both.
Shadow maps are made when a place is first seen, and only the last four places keep theirs.

## Where things come from

The people start from MakeHuman's base body and its photographs of skin, which are in the public domain (CC0).
The surfaces are made from photographs by ambientCG and Poly Haven, in the public domain (CC0) too: [which ones](tools/surfaces/README.md).
The voices are made with Qwen3-TTS (Apache 2.0) from written descriptions; no real person was copied.
The sound effects are built from recordings by Erdie, AGFX, bennstir and HazMatt (CC BY 3.0), and by Kenney, worthahep88,
Ryding, mhtaylor67, Yuval and iankath (CC0), changed as [the credits](assets/sounds/CREDITS.txt) say.
Fonts: Special Elite (Apache 2.0) and Crimson Text (SIL OFL). Everybody who writes something has a hand of their own (`src/face.h`):
La Belle Aurore for Walt, Homemade Apple (Apache 2.0) for Edith Hale, and thirteen more under the SIL OFL. Licences are beside them in `assets/fonts/`.
