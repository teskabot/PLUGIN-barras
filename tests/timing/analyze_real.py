"""Checks word onsets on a real take with no hand-made ground truth.

  1. Acoustic onsets: peaks of the positive spectral flux (where a syllable starts).
     For each whisper word onset (dtw, minus the calibration), distance to the nearest
     acoustic onset; and the same for random times as a baseline.
  2. Tempo: estimated from the onset envelope; then how tightly the word onsets sit on
     the 16th grid (fitted phase), compared with random times.
  3. Writes <take>.clicks.wav: voice on the left, a click at every word onset on the
     (both channels), to check by ear. Named <take>.<model>.clicks.wav.

  python tests/timing/analyze_real.py <take.wav 16k mono> <hyp.tsv> <calib ms> [bpm]
"""
import sys
import wave

import numpy as np

SR = 16000
take, hyp_path, calib = sys.argv[1], sys.argv[2], float(sys.argv[3]) / 1000
bpm_arg = float(sys.argv[4]) if len(sys.argv) > 4 else None

with wave.open(take) as f:
    x = np.frombuffer(f.readframes(f.getnframes()), "<i2").astype(np.float32) / 32768

# --- spectral flux, 10 ms hop
hop, win = 160, 512
n = (len(x) - win) // hop
frames = np.stack([x[i * hop:i * hop + win] * np.hanning(win) for i in range(n)])
mag = np.log1p(100 * np.abs(np.fft.rfft(frames, axis=1)))
flux = np.maximum(0, np.diff(mag, axis=0, prepend=mag[:1])).sum(axis=1)
flux = (flux - np.median(flux)) / (flux.std() + 1e-9)
peaks = np.array([i for i in range(2, n - 2)
                  if flux[i] == flux[i - 2:i + 3].max() and flux[i] > 0.5]) / 100.0


def words(method):
    out = []
    for l in open(hyp_path, encoding="utf-8").read().splitlines()[1:]:
        m, seg, w, on, end, p = l.split("\t")
        if m == method:
            out.append((w, float(on)))
    return out


def nearest(ts, ref):
    return np.array([ref[np.argmin(np.abs(ref - t))] - t for t in ts])


rng = np.random.default_rng(0)
rand = rng.uniform(0.2, len(x) / SR - 0.2, 2000)
print(f"ataques acusticos detectados: {len(peaks)} ({len(peaks) / (len(x) / SR):.1f}/s)")
print(f"{'metodo':<14} {'palabras':>8} {'|d| med':>8} {'<30ms':>6} {'<50ms':>6}   (d = ataque mas cercano - onset)")
d_rand = nearest(rand, peaks) * 1000
print(f"{'azar':<14} {'-':>8} {np.median(np.abs(d_rand)):8.0f} {np.mean(np.abs(d_rand) < 30) * 100:5.0f}% {np.mean(np.abs(d_rand) < 50) * 100:5.0f}%")
results = {}
for method, c in (("tok", 0.0), ("dtw", 0.0), ("dtw-cal", calib)):
    ws = words("tok" if method == "tok" else "dtw")
    on = np.array([t for _, t in ws]) - c
    d = nearest(on, peaks) * 1000
    results[method] = (ws, on)
    print(f"{method:<14} {len(on):8d} {np.median(np.abs(d)):8.0f} {np.mean(np.abs(d) < 30) * 100:5.0f}% {np.mean(np.abs(d) < 50) * 100:5.0f}%   mediana d={np.median(d):+.0f} ms")

# best constant offset for dtw against the acoustic onsets (independent check of the calibration)
raw = results["dtw"][1]
offs = np.arange(-0.25, 0.1, 0.005)
score = [np.mean(np.abs(nearest(raw + o, peaks)) < 0.03) for o in offs]
print(f"offset dtw que mejor calza con los ataques: {offs[int(np.argmax(score))] * 1000:+.0f} ms "
      f"(calibracion sintetica: {-calib * 1000:+.0f} ms)")

# --- tempo
env = np.convolve(np.maximum(flux, 0), np.hanning(5), "same")
ac = np.correlate(env - env.mean(), env - env.mean(), "full")[len(env) - 1:]
lags = np.arange(len(ac)) / 100.0
cands = []
for bpm in np.arange(70, 180.5, 0.5):
    beat = 60 / bpm
    cands.append((sum(ac[int(round(k * beat * 100))] for k in (1, 2, 4) if int(round(k * beat * 100)) < len(ac)), bpm))
est = max(cands)[1]
bpm = bpm_arg or est
print(f"\ntempo estimado: {est:.1f} BPM" + (f"  (usado: {bpm} del usuario)" if bpm_arg else ""))


def grid_fit(on, bpm):
    s = 60 / bpm / 4
    best = None
    for ph in np.arange(0, s, 0.002):
        r = (on - ph) / s
        dev = np.abs(r - np.round(r)) * s * 1000
        cand = (np.median(dev), ph, dev)
        best = cand if best is None or cand[0] < best[0] else best
    return best


for b in sorted({bpm, bpm / 2, bpm * 2} if not bpm_arg else {bpm}):
    if not 60 <= b <= 200:
        continue
    s = 60 / b / 4 * 1000
    print(f"  grilla de 16avos a {b:.1f} BPM (16avo = {s:.0f} ms; azar daria ~{s / 4:.0f} ms):")
    for method in ("tok", "dtw-cal"):
        med, ph, dev = grid_fit(results[method][1], b)
        print(f"    {method:<8} desvio mediano del 16avo mas cercano: {med:4.0f} ms   <25ms: {np.mean(dev < 25) * 100:3.0f}%")
    medr, _, _ = grid_fit(rng.uniform(1, 15, len(raw)), b)
    print(f"    {'azar':<8} desvio mediano del 16avo mas cercano: {medr:4.0f} ms")

# --- click track
click = np.zeros_like(x)
t = np.arange(int(0.012 * SR)) / SR
tick = np.sin(2 * np.pi * 2000 * t) * np.exp(-t * 400) * 0.6
for _, o in zip(*[results["dtw-cal"][0], results["dtw-cal"][1]]):
    a = int(max(0, o) * SR)
    seg = tick[: len(x) - a]
    click[a:a + len(seg)] += seg
tag = hyp_path.split(".")[-3]
out = take.replace(".wav", f".{tag}.clicks.wav")
st = np.stack([x * 0.8 + click, x * 0.8 + click], axis=1)
with wave.open(out, "wb") as f:
    f.setnchannels(2); f.setsampwidth(2); f.setframerate(SR)
    f.writeframes((np.clip(st, -1, 1) * 32767).astype("<i2").tobytes())
print(f"\nclicks: {out}")
with open(take.replace(".wav", f".{tag}.words.tsv"), "w", encoding="utf-8") as f:
    for w, o in zip(results["dtw-cal"][0], results["dtw-cal"][1]):
        f.write(f"{o:.3f}\t{w[0]}\n")
