"""Scores the word onsets from barras_tsprobe against the ground truth of make_tests.py.

For every test / model / method:
  match    words aligned to the ground truth (by text)
  bias     median error (whisper early < 0 < late), in ms
  |e|50    median absolute error, ms          |e|90  90th percentile, ms
  <50ms    share of words within 50 ms
  16th     share of words that land on the right 16th of the grid (grid tests)
  bar      share of words on the right bar (grid tests)

Variants per method:
  raw      whisper's onset as is
  cal      minus a constant bias measured on grid_r2 (a per-model calibration)
  snap     cal, then moved to the strongest energy rise within -100..+60 ms (acoustic onset)

  python tests/timing/score.py [dir]
"""
import difflib
import pathlib
import sys
import unicodedata
import wave

import numpy as np

d = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "build/timing")
BPM = 92.0
SIXTEENTH = 60.0 / BPM / 4
TESTS = ["grid_r2", "grid_r5", "grid_r5_beat", "nat_r2", "nat_r5"]
MODELS = ["small", "large-v3-turbo-q5_0"]


def norm(w):
    w = unicodedata.normalize("NFD", w.lower())
    return "".join(c for c in w if c.isalnum() and not unicodedata.combining(c))


def load_gt(t):
    rows = [l.split("\t") for l in (d / f"{t}.gt.tsv").read_text(encoding="utf-8-sig").splitlines() if l]
    return [(norm(w), float(o), int(line), int(slot)) for w, o, line, slot in rows]


def load_hyp(t, m):
    p = d / f"{t}.{m}.hyp.tsv"
    if not p.exists():
        return {}
    out = {}
    for l in p.read_text(encoding="utf-8").splitlines()[1:]:
        meth, seg, w, on, end, prob = l.split("\t")
        # whisper may glue or split words ("tarimas." / "subir las"): one entry per spoken word
        for k, part in enumerate(w.split()):
            if norm(part):
                out.setdefault(meth, []).append((norm(part), float(on), int(seg)))
    return out


def onset_env(t):
    """Positive change of log energy, 10 ms hop: peaks where a word or syllable starts."""
    with wave.open(str(d / f"{t}.wav")) as f:
        x = np.frombuffer(f.readframes(f.getnframes()), "<i2").astype(np.float32) / 32768
    hop = 160
    n = len(x) // hop
    e = np.log10((x[: n * hop].reshape(n, hop) ** 2).mean(axis=1) + 1e-7)
    return np.maximum(0, np.diff(e, prepend=e[0]))


def snap(on, env):
    i = int(round(on * 100))
    a, b = max(0, i - 10), min(len(env), i + 7)
    return (a + int(np.argmax(env[a:b]))) / 100.0 if b > a else on


def align(gt, hyp):
    sm = difflib.SequenceMatcher(None, [g[0] for g in gt], [h[0] for h in hyp], autojunk=False)
    pairs = []
    for op, a0, a1, b0, b1 in sm.get_opcodes():
        if op == "equal" or (op == "replace" and a1 - a0 == b1 - b0):
            pairs += [(gt[a0 + k], hyp[b0 + k]) for k in range(a1 - a0)]
    return pairs


def stats(pairs, onsets, grid):
    e = np.array([on - g[1] for (g, _), on in zip(pairs, onsets)]) * 1000
    if len(e) == 0:
        return None
    r = dict(bias=np.median(e), m50=np.median(np.abs(e)), m90=np.percentile(np.abs(e), 90), w50=np.mean(np.abs(e) < 50))
    if grid:
        slots = [int(round(on / SIXTEENTH)) for on in onsets]
        r["s16"] = np.mean([s == g[3] for s, (g, _) in zip(slots, pairs)])
        r["bar"] = np.mean([s // 16 == g[3] // 16 for s, (g, _) in zip(slots, pairs)])
    return r


bias = {}
rows = []
for m in MODELS:
    for t in ["grid_r2"] + [x for x in TESTS if x != "grid_r2"]:
        gt, hyp = load_gt(t), load_hyp(t, m)
        if not hyp:
            continue
        env = onset_env(t)
        for meth, hw in sorted(hyp.items()):
            pairs = align(gt, hw)
            raw = [h[1] for _, h in pairs]
            if t == "grid_r2":
                bias[(m, meth)] = float(np.median([on - g[1] for (g, _), on in zip(pairs, raw)]))
            b = bias.get((m, meth), 0.0)
            cal = [on - b for on in raw]
            for var, ons in (("raw", raw), ("cal", cal), ("snap", [snap(o, env) for o in cal])):
                s = stats(pairs, ons, t.startswith("grid"))
                if s:
                    rows.append((m, t, meth, var, f"{len(pairs)}/{len(gt)}", s))

print(f"{'modelo':<8} {'test':<13} {'met':<4} {'var':<5} {'match':>6} {'bias':>6} {'|e|50':>6} {'|e|90':>6} {'<50ms':>6} {'16th':>6} {'bar':>6}")
for m, t, meth, var, match, s in rows:
    mm = "small" if m == "small" else "turbo"
    g = lambda k: f"{s[k] * 100:5.0f}%" if k in s else "     -"
    print(f"{mm:<8} {t:<13} {meth:<4} {var:<5} {match:>6} {s['bias']:6.0f} {s['m50']:6.0f} {s['m90']:6.0f} {g('w50'):>6} {g('s16'):>6} {g('bar'):>6}")
print("\nbias de calibracion (medido en grid_r2, ms):", {f"{k[0][:5]}/{k[1]}": round(v * 1000) for k, v in bias.items()})
