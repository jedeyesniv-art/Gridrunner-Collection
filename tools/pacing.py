# pacing.py <timing.csv> [skip_presents] - frame pacing from a windowed retro8 --timing log: the present interval,
# how many emulated frames each present carried, and where the pattern breaks (a frame shown for one refresh more or
# less than its neighbours - judder), plus slow presents / emulation.
import csv, statistics, sys
from collections import Counter

rows = [list(map(float, r)) for r in csv.reader(open(sys.argv[1]))]
skip = int(sys.argv[2]) if len(sys.argv) > 2 else 120
rows = rows[skip:]
t = [r[1] for r in rows]
dt = [(b - a) / 1000 for a, b in zip(t, t[1:])]
frames = [int(r[2]) for r in rows]
print('presents', len(rows), ' interval ms: median %.3f  min %.3f  max %.3f' % (statistics.median(dt), min(dt), max(dt)))
refresh = statistics.median(dt)
print('display ~%.2f Hz' % (1000 / refresh))
print('emulated frames per present:', dict(sorted(Counter(frames).items())))
slow = [(i + skip, round(d, 2)) for i, d in enumerate(dt) if d > refresh * 1.5]
print('presents taking > 1.5 refreshes (missed vsync):', len(slow), slow[:10])
# how long each emulated frame stayed on screen, in refreshes
holds, run = [], 0
for f in frames:
    run += 1
    if f > 0:
        holds.append(run)
        run = 0
c = Counter(holds)
print('refreshes each new frame was held:', dict(sorted(c.items())))
common = c.most_common(1)[0][0]
odd = [i for i, h in enumerate(holds) if h != common]
secs = (t[-1] - t[0]) / 1e6
print('frames held an odd number of refreshes: %d in %.1f s (one every %.2f s)' % (len(odd), secs, secs / max(1, len(odd))))
print('present call us: median', statistics.median(r[4] for r in rows), 'max', max(r[4] for r in rows))
print('emulation per present us: max', max(r[3] for r in rows))
