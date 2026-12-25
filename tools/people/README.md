# The people

Everybody in the game is made by the scripts in this folder, in Blender, from MakeHuman's free base body. The game
only reads what comes out: `assets/people/<name>.fig` (the mesh, its bones, a blink, an open mouth, for some a second
face to change to, and hair that can float), two pictures of each face, and the photographs in the story.

    pip install bpy numpy scipy numba pillow        # Blender 5.3 as a Python module, Python 3.13
    export MPFB_DATA=/path/to/data                  # holds mpfb2/ and faceunits01/, see below
    export SKIN_PHOTOS=/path/to/textures            # photographs of skin, see below
    python make.py                                  # all of them, or name some: python make.py dot
    python make.py earl --quick --look /tmp         # keep the painted skin, and render three pictures
    python told.py                                  # the ones who stand in the mud, or name some: python told.py wife
    python family.py                                # the last minutes: Walt, his daughter, and Earl with a mug: walt, cook, nancy, husband
    python team.py                                  # the bowling team, and their picture: python team.py picture
    python watch.py                                 # Howard's watch, with Helen in it: helen, portrait, picture
    python album.py                                 # the girl in the wallet, without her face and with it, and the last day of Harken: h00 to h17, lastday, girl
    python found.py                                 # the seven snapshots on the board in the office: p51 to p57

| File | What it does |
| --- | --- |
| `cast.py` | who is who: the shape of each body and face, what it does at rest (`REST`), and the other face (`MOOD`) |
| `stance.py` | how each one stands or sits, and holds their hands |
| `barber.py` | hair, brows, a cap, a pair of spectacles |
| `outfit.py` | clothes, hung by Blender's cloth solver (`drape.py`) |
| `skin.py`, `head.py` | the skin: a photograph laid on the head, and age, stubble, creases and pores painted over it |
| `make.py`, `figure.py` | puts it all together and writes the file; `src/figure.cpp` reads it |
| `told.py` | what the water made of people: the same bodies under silt, weed and shells, and a light one for far away |
| `family.py` | the four who are only seen at the end. Two of them only from behind, so their skin is small |
| `team.py`, `watch.py`, `album.py`, `found.py` | the photographs and the watch, rendered here once |
| `look.py` | pictures to check the work by |

What is made of somebody is kept in the folder `PEOPLE_CACHE` names, if it names one, and used again. `husband` is Earl made over, so
make them both after a change to Earl, and the husband with a cache of his own: the game puts one's face on the other and stops if they do not match.

A new person needs an entry in each of the first four, and in `make.py`. One who only stands there needs one in `told.py`.

The base body, its shapes, bones and the face movements are MakeHuman's and are in the public domain (CC0). The
folder `anny/data` of the Python package `anny` holds them ready to use; only `mpfb2` and `faceunits01` are read.
The photographs of skin are MakeHuman's too, and CC0: `assets/textures` in the npm package `ara3d-data`.
