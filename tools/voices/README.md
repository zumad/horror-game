# The voices

Every line in `src/*_script.cpp` can have a recording in `assets/voices`, named after who says it, the first few words
and a checksum of all of them. A line with no recording is a subtitle. A line that is reworded has a new name, so it goes
back to being a subtitle until it is recorded again.

Nobody was imitated. The voices are made by [Qwen3-TTS](https://github.com/QwenLM/Qwen3-TTS) (Apache 2.0) from the
descriptions in `cast.json`, and then speak the lines.

| | |
|---|---|
| `lines.cpp` | lists every line: `cmake --build build --target lines && build/lines > tools/voices/lines.tsv` |
| `cast.json` | who they are, and the moods they speak in. The first is the usual one |
| `moods.txt` | which lines are said in another mood |
| `says.txt` | what to read out where the spelling misleads |
| `sounds.json` | what a throat does that is not a line: `record.py sounds` |
| `record.py` | makes the voices, says each line a few times, listens to every take and keeps the best |
| `master.sh` | levels the takes and puts them in `assets/voices` (needs ffmpeg) |

After changing or adding lines, make `lines.tsv` again. Then, on a machine with a graphics card:

```
pip install torch torchaudio --index-url https://download.pytorch.org/whl/cu126
pip install -r tools/voices/requirements.txt
python tools/voices/record.py cast      # once. Keep out/cast: it is what the voices are
python tools/voices/record.py lines     # only the lines that are not in out/lines yet
sh tools/voices/master.sh tools/voices/out/lines
```

`--autoplay` lists the lines that have no recording. A new person needs a name in `voiceName` (`src/story.cpp`), a part in
`cast.json`, and `Chapter::mouthOf` to say where they are.
