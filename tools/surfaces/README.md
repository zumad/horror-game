# Surfaces

The stone, wood, plaster, rust, cloth and mud of the game are photographs. `make.py` cuts them down to 1024 by 1024, dirties
them, sets their average color, and writes two pictures for each layer of the material array to `assets/surfaces/`: what color
it is, and which way it leans and how rough it is.

```
python3 -I tools/surfaces/make.py SCANS assets/surfaces            # all of them
python3 -I tools/surfaces/make.py SCANS assets/surfaces mud bark   # two of them
```

It needs `numpy` and `pillow`. Build again afterwards: the pictures are part of the program.

The average color of a layer has to stay what `src/lightfield.cpp` says it is (`kBack`): the light in the rooms was worked out
with it. The program prints it.

## Where the photographs come from

All of them are in the public domain (CC0 1.0), so nobody has to be named. These are the names of the sets, and who took them:

| Layer | Sets |
| --- | --- |
| stone | mossy_rock, rock_05 |
| mud, silt | coast_sand_01, sandstone_cracks |
| litter | forrest_ground_01 |
| gravel | rocky_trail |
| bark | bark_brown_02 |
| iron | rock_05 |
| wood | PaintedWood009C |
| varnish | Wood027, Concrete034 |
| concrete | Concrete028, Concrete034, plaster_grey_04 |
| plaster | plaster_grey_04, Wallpaper002C, Concrete034 |
| paint | PaintedPlaster004, plaster_grey_04, rock_05 |
| lead | Concrete034 |
| steel | Metal009, Concrete034 |
| check, laminate | Marble012, Concrete034 |
| vinyl | Rubber004, PaintedPlaster004, plaster_grey_04 |
| knit | Fabric019, plaster_grey_04 |
| canvas, cloth | Fabric031, plaster_grey_04 |

Names with small letters are from [Poly Haven](https://polyhaven.com/textures), the others from [ambientCG](https://ambientcg.com).
Look a name up there, take the 1K or 2K JPG with an OpenGL normal map, and unpack every set into a folder of its own under `SCANS`.

What is not in the table (the overcoat, pondweed, shells, leather, glass, paper, bakelite, chrome, glazed tile) is painted by
`assets/shaders/matgen.frag.glsl` when the game starts.
