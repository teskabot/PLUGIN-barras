"""Word error rate of each audio_ctx mode from barras_ctxbench, against lyrics.txt.

  python tests/timing/ctxscore.py <out.tsv> [lyrics.txt]
"""
import collections
import pathlib
import sys
import unicodedata


def norm(s):
    s = unicodedata.normalize("NFD", s.lower())
    s = "".join(c for c in s if not unicodedata.combining(c))
    return "".join(c if c.isalnum() else " " for c in s).split()


def wer(ref, hyp):
    d = list(range(len(hyp) + 1))
    for i, r in enumerate(ref, 1):
        prev, d[0] = d[0], i
        for j, h in enumerate(hyp, 1):
            prev, d[j] = d[j], min(d[j] + 1, d[j - 1] + 1, prev + (r != h))
    return d[-1]


out = pathlib.Path(sys.argv[1])
lyr = pathlib.Path(sys.argv[2] if len(sys.argv) > 2 else pathlib.Path(__file__).with_name("lyrics.txt"))
refs = [norm(l) for l in lyr.read_text(encoding="utf-8").splitlines() if l.strip()]

errs, words, ms = collections.Counter(), collections.Counter(), collections.Counter()
for row in out.read_text(encoding="utf-8").splitlines()[1:]:
    mode, seg, t, text = (row.split("\t") + [""])[:4]
    ref = refs[int(seg)]
    errs[mode] += wer(ref, norm(text))
    words[mode] += len(ref)
    ms[mode] += int(t)

for mode in errs:
    print(f"{mode:<8} WER {errs[mode] / words[mode] * 100:5.1f}%   {ms[mode]:7d} ms")
