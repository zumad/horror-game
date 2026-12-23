# The people

Dot, Earl and Harry are made by the scripts in this folder, in Blender, from MakeHuman's free base body. The game
only reads what comes out: `assets/people/<name>.fig` (the mesh, its bones, a blink and an open mouth) and two
pictures of each face.

    pip install bpy numpy scipy numba pillow        # Blender 5.3 as a Python module, Python 3.13
    export MPFB_DATA=/path/to/data                  # holds mpfb2/ and faceunits01/, see below
    python make.py                                  # all of them, or name some: python make.py dot
    python make.py earl --quick --look /tmp         # keep the painted skin, and render three pictures

| File | What it does |
| --- | --- |
| `cast.py` | who is who: the shape of each body and face |
| `stance.py` | how each one stands or sits, and holds their hands |
| `barber.py` | hair, brows, a cap, a pair of spectacles |
| `outfit.py` | clothes, hung by Blender's cloth solver (`drape.py`) |
| `skin.py`, `head.py` | the painted skin |
| `make.py`, `figure.py` | puts it all together and writes the file; `src/figure.cpp` reads it |

A new person needs an entry in each of the first four, and in `make.py`.

The base body, its shapes, bones and the face movements are MakeHuman's and are in the public domain (CC0). The
folder `anny/data` of the Python package `anny` holds them ready to use; only `mpfb2` and `faceunits01` are read.
