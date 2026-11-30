"""Builds test WAVs with known word onsets from the TTS output of gen_tts.ps1.

  grid_r{2,5}.wav       every word starts exactly on a 16th of a 92 BPM 4/4 grid
                        (rhythmic, like rap over a beat). Ground truth is exact.
  grid_r5_beat.wav      same, with drum bleed and noise underneath (headphone spill)
  nat_r{2,5}.wav        whole lines with natural prosody; ground truth is the TTS
                        engine's word positions (approximate, ~±30 ms)

For each test: <name>.wav (16 kHz mono), <name>.gt.tsv (word, onset s, line, 16th slot or -1)
and <name>.seg.tsv (start, end s of each phrase, as the transcriber would cut it).

  python tests/timing/make_tests.py [ttsDir] [outDir]
"""
import math
import pathlib
import sys
import wave

import numpy as np

SR = 16000
BPM = 92.0
SIXTEENTH = 60.0 / BPM / 4
BAR = SIXTEENTH * 16
PRE, POST = 0.3, 0.35   # pre-roll / tail the transcriber keeps around a phrase

tts = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "build/timing/tts")
out = pathlib.Path(sys.argv[2] if len(sys.argv) > 2 else "build/timing")
out.mkdir(parents=True, exist_ok=True)


def raw(path):
    return np.frombuffer(path.read_bytes(), dtype="<i2").astype(np.float32) / 32768.0


def trim(x):
    """Cut leading/trailing silence: first/last 5 ms frame above 3 % of the peak."""
    f = 80
    n = len(x) // f
    e = np.abs(x[: n * f]).reshape(n, f).max(axis=1)
    on = np.nonzero(e > 0.03 * e.max())[0]
    return x[on[0] * f:(on[-1] + 1) * f]


def write_wav(path, x):
    x = np.clip(x, -1, 1)
    with wave.open(str(path), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes((x * 32767).astype("<i2").tobytes())


def write_test(name, audio, gt, segs):
    write_wav(out / f"{name}.wav", audio)
    with open(out / f"{name}.gt.tsv", "w", encoding="utf-8") as f:
        for w, t, line, slot in gt:
            f.write(f"{w}\t{t:.4f}\t{line}\t{slot}\n")
    with open(out / f"{name}.seg.tsv", "w", encoding="utf-8") as f:
        for a, b in segs:
            f.write(f"{max(0.0, a - PRE):.4f}\t{min(len(audio) / SR, b + POST):.4f}\n")
    print(f"{name}: {len(audio) / SR:.1f} s, {len(gt)} palabras, {len(segs)} frases")


n_lines = len(list(tts.glob("line_r2_*.raw")))


def grid(rate):
    buf = np.zeros(int(SR * BAR * (2 * n_lines + 2)), np.float32)
    gt, segs = [], []
    for i in range(n_lines):
        slot = 16 + 32 * i                # each line starts on a downbeat, every 2 bars
        start = None
        j = 0
        while (tts / f"word_r{rate}_{i}_{j}.raw").exists():
            w = trim(raw(tts / f"word_r{rate}_{i}_{j}.raw"))
            word = (tts / f"word_r{rate}_{i}_{j}.txt").read_text(encoding="utf-8-sig").strip()
            t = slot * SIXTEENTH
            a = int(round(t * SR))
            buf[a:a + len(w)] += w
            gt.append((word, t, i, slot))
            start = t if start is None else start
            end = t + len(w) / SR
            slot += max(1, math.ceil(len(w) / SR / SIXTEENTH - 0.15))   # slight overlap allowed
            j += 1
        segs.append((start, end))
    return buf, gt, segs


def drums(n):
    """Kick on every beat, hat on 8ths, quiet: what leaks from headphones into the mic."""
    x = np.zeros(n, np.float32)
    rng = np.random.default_rng(1)
    k = np.arange(int(0.25 * SR)) / SR
    kick = np.sin(2 * np.pi * (50 + 90 * np.exp(-k * 30)) * k) * np.exp(-k * 12)
    h = np.arange(int(0.05 * SR)) / SR
    hat = rng.standard_normal(len(h)) * np.exp(-h * 90)
    hat = np.diff(hat, prepend=0)          # crude high-pass
    t = 0.0
    while t < n / SR:
        a = int(t * SR)
        seg = kick[: n - a]
        x[a:a + len(seg)] += seg * 0.06
        for off in (0.0, SIXTEENTH * 2):
            b = int((t + off) * SR)
            if b < n:
                s = hat[: n - b]
                x[b:b + len(s)] += s * 0.03
        t += SIXTEENTH * 4
    return x + rng.standard_normal(n).astype(np.float32) * 0.002


def natural(rate):
    parts, gt, segs = [np.zeros(int(0.5 * SR), np.float32)], [], []
    t0 = 0.5
    for i in range(n_lines):
        x = raw(tts / f"line_r{rate}_{i}.raw")
        rows = [r.split("\t") for r in (tts / f"line_r{rate}_{i}.tsv").read_text(encoding="utf-8-sig").splitlines() if r]
        for w, ms in rows:
            gt.append((w.strip(",.;:"), t0 + int(ms) / 1000.0, i, -1))
        segs.append((t0, t0 + len(x) / SR))
        parts += [x, np.zeros(int(1.2 * SR), np.float32)]
        t0 += len(x) / SR + 1.2
    return np.concatenate(parts), gt, segs


for r in (2, 5):
    write_test(f"grid_r{r}", *grid(r))
    write_test(f"nat_r{r}", *natural(r))

a, g, s = grid(5)
write_test("grid_r5_beat", a + drums(len(a)), g, s)
