"""Records every line of the game with Qwen3-TTS. See README.md.

  python record.py cast           make candidates for each voice and mood, and pick the ones that match
  python record.py lines          say every line that has no recording yet in out/lines
  python record.py lines --only walt-stone   say the lines whose names start like that again
  python record.py lines --only walt-stone,vo-it-was --keep   the same for several, and leave every take in out/takes
  python record.py sounds         what a throat does that is not a line (sounds.json), every take in out/takes
"""
import argparse
import csv
import dataclasses
import difflib
import json
import re
from pathlib import Path

import numpy as np
import soundfile as sf
import torch
from qwen_tts import Qwen3TTSModel

HERE = Path(__file__).parent
RATE = 24000


def table(name, split):
    rows = [r.strip() for r in (HERE / name).read_text(encoding="utf-8").splitlines()]
    return [tuple(p.strip() for p in r.split(split, 1)) for r in rows if r and not r.startswith("#")]


def load(kind, args):
    size = args.size if kind == "Base" else "1.7B"
    return Qwen3TTSModel.from_pretrained(
        f"Qwen/Qwen3-TTS-12Hz-{size}-{kind}", device_map=args.device, dtype=getattr(torch, args.dtype), attn_implementation="sdpa")


class Ear:
    """Writes down what it hears, to catch a take with words missing or added."""

    def __init__(self):
        from faster_whisper import WhisperModel
        self.model = WhisperModel("small.en", device="cpu", compute_type="int8")

    def score(self, wav, rate, text):
        import librosa
        heard, _ = self.model.transcribe(
            librosa.resample(wav.astype(np.float32), orig_sr=rate, target_sr=16000), beam_size=2,
            initial_prompt="Harken, Howard Pask, Mr. Dunning, Metcalf, Earl, Orlon.")
        heard = " ".join(s.text for s in heard)
        return difflib.SequenceMatcher(None, plain(text), plain(heard), autojunk=False).ratio(), heard.strip()


NUMBERS = {"1": "one", "2": "two", "3": "three", "4": "four", "5": "five", "6": "six", "10": "ten", "11": "eleven", "14": "fourteen",
           "28": "twentyeight", "29": "twentynine", "35": "thirtyfive", "42": "fortytwo", "43": "fortythree", "200": "twohundred",
           "1861": "eighteensixtyone", "1909": "nineteennine", "1941": "nineteenfortyone", "1953": "nineteenfiftythree"}


def plain(text):
    text = re.sub(r"\d+", lambda m: NUMBERS.get(m[0], m[0]), text.lower().replace("mr.", "mister").replace("mrs.", "missus"))
    return re.sub(r"[^a-z0-9]", "", text)


def trimmed(wav, rate):
    """Only the speech, with a little air around it."""
    step = rate // 100
    loud = np.array([np.sqrt(np.mean(wav[i:i + step] ** 2)) for i in range(0, len(wav) - step, step)])
    if not len(loud) or not np.isfinite(wav).all():
        return None
    on = np.flatnonzero(loud > max(loud.max() * 0.02, 1e-4))
    if not len(on):
        return None
    return wav[max(0, on[0] - 4) * step:(on[-1] + 14) * step]


def cut_off(wav, rate):
    """The model sometimes stops in the middle of the last sound: how loud the very end is, against the loudest."""
    step = rate // 100
    loud = np.array([np.sqrt(np.mean(wav[i:i + step] ** 2)) for i in range(0, len(wav) - step + 1, step)])
    return float(loud[-3:].max() / max(loud.max(), 1e-6))


def alike(a, b):
    a, b = a.float().flatten(), b.float().flatten()
    return float(torch.dot(a, b) / (a.norm() * b.norm()))


def feeling(wav, rate):
    """How far the pitch travels, in semitones: 3 is a man reading a list, 8 and more is a man who means it."""
    import librosa
    low = librosa.resample(wav.astype(np.float32), orig_sr=rate, target_sr=12000)
    f0, voiced, _ = librosa.pyin(low, fmin=60, fmax=400, sr=12000, frame_length=1024, hop_length=240)
    f0 = f0[voiced & np.isfinite(f0)]
    return float(12 * np.log2(np.percentile(f0, 92) / np.percentile(f0, 8))) if len(f0) > 12 else 0.0


def manner(person, mood):
    """What the voice is told: an acted mood gets the bare voice, without the habits that would hold it back."""
    d = person["moods"][mood]
    return f"{person['timbre'] if d.get('acted') else person['voice']} {d['how']}"


def voice_of(base, wav, rate):
    return base.create_voice_clone_prompt(ref_audio=(wav, rate), x_vector_only_mode=True)[0].ref_spk_embedding


def cast(args):
    people = json.loads((HERE / "cast.json").read_text(encoding="utf-8"))
    out = HERE / "out" / "cast"
    out.mkdir(parents=True, exist_ok=True)
    want = [(w, m, p, d) for w, p in people.items() for m, d in p["moods"].items() if f"{w}-{m}".startswith(tuple(args.only.split(",")))]
    model = load("VoiceDesign", args)
    for who, mood, p, d in want:
        for k in range(args.takes):
            file = out / f"{who}-{mood}-{k}.wav"
            if file.exists():
                continue
            torch.manual_seed(1957 + k)
            wavs, rate = model.generate_voice_design(text=d["says"], language="English", instruct=manner(p, mood))
            wav = trimmed(wavs[0], rate)
            if wav is not None:
                sf.write(file, wav, rate)
            print(file.name, flush=True)
    del model
    torch.cuda.empty_cache()

    # The first mood sets the voice: the take most like the others. In the other moods, the take most like that one.
    ear, base = Ear(), load("Base", args)
    chosen = json.loads((out / "chosen.json").read_text()) if (out / "chosen.json").exists() else {}
    main = {}
    for who in {w for w, m, p, d in want if m != next(iter(p["moods"]))}:
        first = next(iter(people[who]["moods"]))
        if f"{who}-{first}" in chosen and (who, first) not in [(w, m) for w, m, _, _ in want]:
            main[who] = voice_of(base, *sf.read(out / chosen[f"{who}-{first}"], dtype="float32"))
    for who, mood, p, d in want:
        takes = []
        for file in sorted(out.glob(f"{who}-{mood}-*.wav")):
            wav, rate = sf.read(file, dtype="float32")
            score, heard = ear.score(wav, rate, d["says"])
            print(f"{file.name}  words {score:.2f}  {len(wav) / rate:.1f} s  {heard}", flush=True)
            if score > 0.9:
                takes.append((file.name, voice_of(base, wav, rate), feeling(wav, rate) if d.get("acted") else 0.0))
                print(f"    voice {alike(takes[-1][1], main[who]) if who in main else 0:.3f}  feeling {takes[-1][2]:.1f}", flush=True)
        if not takes:
            raise SystemExit(f"no usable take of {who} {mood}: run again with more --takes")
        def fit(t):
            others = [main[who]] if who in main else [o[1] for o in takes if o is not t] or [t[1]]
            return sum(alike(t[1], o) for o in others) / len(others)
        best = max(takes, key=lambda t: fit(t) + 0.012 * min(t[2], 12))  # an acted mood: like him, and felt
        likeness = fit(best)
        main.setdefault(who, best[1])
        chosen[f"{who}-{mood}"] = best[0]
        print(f"-> {who} {mood}: {best[0]}  likeness {likeness:.3f}", flush=True)
    (out / "chosen.json").write_text(json.dumps(chosen, indent=1))


def sounds(args):
    out = HERE / "out" / "takes"
    model = load("VoiceDesign", args)
    people = json.loads((HERE / "cast.json").read_text(encoding="utf-8"))
    for name, d in json.loads((HERE / "sounds.json").read_text(encoding="utf-8")).items():
        if not name.startswith(args.only):
            continue
        (out / name).mkdir(parents=True, exist_ok=True)
        k = 0
        for how in d["how"]:
            for text in d["says"]:
                for _ in range(args.takes):
                    torch.manual_seed(args.seed + k)
                    torch.cuda.empty_cache()
                    wavs, rate = model.generate_voice_design(
                        text=text, language="English", instruct=f"{people[d['who']]['voice']} {how}", max_new_tokens=200)
                    wav = trimmed(wavs[0], rate)
                    if wav is not None:
                        sf.write(out / name / f"{k:02d}.wav", wav, rate)
                    print(name, k, how[:40], "|", text, flush=True)
                    k += 1


def act(args, people, todo):
    """Has every line acted out once by whoever the description brings: right in the feeling, not yet in the voice."""
    model = load("VoiceDesign", args)
    for name, (who, mood, text) in todo.items():
        folder = HERE / "out" / "acted" / name
        folder.mkdir(parents=True, exist_ok=True)
        for k in range(args.guides):
            if (folder / f"{k}.wav").exists():
                continue
            torch.manual_seed(args.seed + k)
            torch.cuda.empty_cache()
            wavs, rate = model.generate_voice_design(text=text, language="English", instruct=manner(people[who], mood), max_new_tokens=400)
            wav = trimmed(wavs[0], rate)
            if wav is not None:
                sf.write(folder / f"{k}.wav", wav, rate)
        print("acted", name, mood, flush=True)
    del model
    torch.cuda.empty_cache()


def guide(args, base, ear, name, text, him):
    """The acted take that is most like him and most felt, as something for his voice to follow."""
    best = None
    for file in sorted((HERE / "out" / "acted" / name).glob("*.wav")):
        wav, rate = sf.read(file, dtype="float32")
        words, _ = ear.score(wav, rate, text)
        voice, felt = alike(voice_of(base, wav, rate), him), feeling(wav, rate)
        print(f"  acted {file.stem}  words {words:.2f}  voice {voice:.3f}  feeling {felt:.1f}", flush=True)
        mark = min(words, 0.97) + voice + 0.012 * min(felt, 12)
        if words > 0.9 and (best is None or mark > best[0]):
            best = (mark, wav, rate)
    return best and base.create_voice_clone_prompt(ref_audio=best[1:], ref_text=text)


def lines(args):
    people = json.loads((HERE / "cast.json").read_text(encoding="utf-8"))
    actor = {s: who for who, p in people.items() for s in p["speaks"]}
    chosen = json.loads((HERE / "out" / "cast" / "chosen.json").read_text())
    moods, says = [(b, a) for a, b in table("moods.txt", None)], table("says.txt", "|")
    out = HERE / "out" / args.into
    out.mkdir(parents=True, exist_ok=True)

    todo = {}
    with open(HERE / "lines.tsv", encoding="utf-8", newline="") as f:
        for _, name, who, text in csv.reader(f, delimiter="\t", quoting=csv.QUOTE_NONE):
            person = actor[who]
            mood = next((m for start, m in moods if name.startswith(start)), next(iter(people[person]["moods"])))
            text = next((t for start, t in says if name.startswith(start)), text)
            if name.startswith(tuple(args.only.split(","))) and (args.only or not (out / f"{name}.wav").exists()):
                todo[name] = (person, mood, text)
    print(len(todo), "lines to say", flush=True)

    if args.way == "act":
        act(args, people, {n: t for n, t in todo.items() if people[t[0]]["moods"][t[1]].get("acted")})
    ear, base = Ear(), load("Base", args)
    prompts, own = {}, {}
    for key, file in chosen.items():
        who, mood = key.split("-")
        wav, rate = sf.read(HERE / "out" / "cast" / file, dtype="float32")
        prompts[who, mood] = base.create_voice_clone_prompt(ref_audio=(wav, rate), ref_text=people[who]["moods"][mood]["says"])
        own.setdefault(who, prompts[who, mood][0].ref_spk_embedding)
        if mood == next(iter(people[who]["moods"])):
            own[who] = prompts[who, mood][0].ref_spk_embedding

    log = open(HERE / "out" / "log.tsv", "a", encoding="utf-8")
    for n, (name, (who, mood, text)) in enumerate(sorted(todo.items(), key=lambda t: t[1][:2])):
        prompt, best, acted = prompts[who, mood], None, people[who]["moods"][mood].get("acted")
        if acted and args.way == "act":
            prompt = guide(args, base, ear, name, text, own[who]) or prompt
        if acted and args.way != "mood":  # the acting from the clip, the voice from the man himself
            prompt = [dataclasses.replace(prompt[0], ref_spk_embedding=own[who])]
        him = own[who] if acted else prompt[0].ref_spk_embedding
        torch.cuda.empty_cache()  # or it piles up until it no longer fits an 8 GB card
        for round_ in range(args.rounds):
            torch.manual_seed(args.seed + round_)
            wavs, rate = base.generate_voice_clone(
                text=[text] * args.takes, language=["English"] * args.takes, voice_clone_prompt=prompt * args.takes, max_new_tokens=400)
            for k, wav in enumerate(wavs):
                cut = cut_off(wav, rate)
                wav = trimmed(wav, rate)
                if wav is None:
                    continue
                words, heard = ear.score(wav, rate, text)
                pace = len(plain(text)) / (len(wav) / rate)  # letters a second; people manage 5 to 19
                voice, felt = alike(voice_of(base, wav, rate), him), feeling(wav, rate) if acted else 0.0
                odd = max(0.0, pace - 19) * 0.05 + (max(0.0, 5 - pace) * 0.1 if len(text) > 12 else 0.0) + max(0.0, cut - 0.03) * 2
                mark = min(words, 0.97) + 0.5 * voice + 0.01 * min(felt, 12) - odd
                if args.keep:
                    (HERE / "out" / "takes" / name).mkdir(parents=True, exist_ok=True)
                    sf.write(HERE / "out" / "takes" / name / f"{round_}{k}.wav", wav, rate)
                    print(f"  {round_}{k}  mark {mark:.3f}  words {words:.2f}  voice {voice:.3f}  feeling {felt:.1f}  end {cut:.3f}  {heard}", flush=True)
                if best is None or mark > best[0]:
                    best = (mark, wav, words, voice, pace, heard, felt)
            if best and best[2] > 0.93 and not args.keep:
                break
        if best is None:
            print("NOTHING USABLE:", name, flush=True)
            continue
        sf.write(out / f"{name}.wav", best[1], rate)
        row = f"{name}\t{who}-{mood}\t{best[2]:.2f}\t{best[3]:.3f}\t{best[4]:.1f}\t{len(best[1]) / rate:.2f}\t{text}\t{best[5]}\t{best[6]:.1f}"
        print(f"{n + 1}/{len(todo)}  {row}", flush=True)
        print(row, file=log, flush=True)


if __name__ == "__main__":
    a = argparse.ArgumentParser()
    a.add_argument("what", choices=["cast", "lines", "sounds"])
    a.add_argument("--only", default="")
    a.add_argument("--way", default="mood", choices=["mood", "blend", "act"],
                   help="how an acted mood is said: from the mood's clip; the same in his first voice; or line by line, acted out first")
    a.add_argument("--guides", type=int, default=4)
    a.add_argument("--into", default="lines")
    a.add_argument("--keep", action="store_true")
    a.add_argument("--takes", type=int, default=0)
    a.add_argument("--rounds", type=int, default=3)
    a.add_argument("--seed", type=int, default=1957)
    a.add_argument("--device", default="cuda:0")
    a.add_argument("--dtype", default="float16")
    a.add_argument("--size", default="1.7B", choices=["1.7B", "0.6B"])
    args = a.parse_args()
    args.takes = args.takes or (6 if args.what == "cast" else 3)
    with torch.inference_mode():
        {"cast": cast, "lines": lines, "sounds": sounds}[args.what](args)
