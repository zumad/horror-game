# Printed things

Newspapers, wall maps, blueprints, notices, cards and enamel signs. `make.py` draws them, `ink.py` is the paper, the ink and the
rust, `words.py` is what the newspapers say.

    pip install pillow numpy
    python3 tools/prints/make.py FONTS [names]

With no names it makes all of them. They go to `assets/prints/NAME.jpg`, are built into the program, and are hung in a room with
`pin`, `lay`, `print` or `tin` (`src/place.h`). A print needs no new light in the room.

`found-p5x.jpg`, the snapshots on the office board, are people: `tools/people/found.py`.

FONTS is a folder of `.ttf` files. They are the `@fontsource` packages from npm, all under the SIL Open Font License 1.1, turned
from `.woff2` into `.ttf` with fontTools: old-standard-tt, oswald, anton, alfa-slab-one, unifrakturcook, lobster-two,
league-gothic, libre-franklin, josefin-sans, abril-fatface, libre-baskerville. `FACES` in `ink.py` says which file is which. The
fonts are only used to draw these pictures; none is shipped.

`photos/` are pictures of the game itself.

What is printed has to agree with the story: Thursday, November 14, 1957. Harken was cleared on October 7, 1928. The gates close
at six on Friday morning.
