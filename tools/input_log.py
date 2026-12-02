"""Reads retro8's input log (setting input_log = on: <userdata>\\logs\\input_<version>.csv) and finds moves nobody made.

python -I tools/input_log.py <input_x.csv> [--deadzone 0.24] [--window 12]

Each change of the player's cell is put down to:
  input      directions were given in the last `window` frames, the stick (or the d-pad) pushed for them
  ours       directions were given but the stick sat inside the dead zone and the d-pad was free throughout - our
             controls made a move by themselves
  game       no directions in the last `window` frames - the game moved it (or a death / a new level placed it)
and a stick that leaves the dead zone for a frame or two only (a brush, a spring back past centre) is listed too.
Each suspect move prints the frames before it.
"""
import csv
import math
import sys


def main():
    args = sys.argv[1:]
    path = args[0]
    dz = float(args[args.index('--deadzone') + 1]) if '--deadzone' in args else 0.24
    win = int(args[args.index('--window') + 1]) if '--window' in args else 12
    rows = []
    with open(path, newline='') as f:
        for r in csv.DictReader(f):
            rows.append({'frame': int(r['frame']), 'ms': int(r['ms']), 'x': float(r['stick_x']), 'y': float(r['stick_y']),
                         'px': int(r['dpad_x']), 'py': int(r['dpad_y']), 'fire': int(r['fire']), 'dirs': r['dirs'],
                         'cx': int(r['cell_x']), 'cy': int(r['cell_y'])})
    counts = {'input': 0, 'ours': 0, 'game': 0}
    suspects = []
    for i in range(1, len(rows)):
        a, b = rows[i - 1], rows[i]
        if (a['cx'], a['cy']) == (b['cx'], b['cy']):
            continue
        jump = abs(b['cx'] - a['cx']) > 1 or abs(b['cy'] - a['cy']) > 1
        back = rows[max(0, i - win):i]
        given = [r for r in back if r['dirs']]
        pushed = [r for r in back if math.hypot(r['x'], r['y']) > dz or r['px'] or r['py']]
        if not given:
            kind = 'game'
        elif not pushed:
            kind = 'ours'
        else:
            kind = 'input'
        counts[kind] += 1
        if kind != 'input' and not jump:   # (a jump: a death or a new level placing the ship)
            suspects.append((kind, i))
    # brushes: the stick out of the dead zone for 1-2 frames between rests
    brushes = []
    out = [math.hypot(r['x'], r['y']) > dz for r in rows]
    i = 0
    while i < len(rows):
        if out[i]:
            j = i
            while j < len(rows) and out[j]:
                j += 1
            if j - i <= 2 and (i == 0 or not out[i - 1]):
                brushes.append(i)
            i = j
        else:
            i += 1
    print(f'{len(rows)} frames, {sum(counts.values())} moves: {counts["input"]} by input, {counts["ours"]} by our '
          f'controls alone, {counts["game"]} by the game; {len(brushes)} brief stick brushes')
    for kind, i in suspects:
        b = rows[i]
        print(f'\n{kind.upper()}: frame {b["frame"]} ({b["ms"] / 1000:.1f} s) cell {rows[i - 1]["cx"]},{rows[i - 1]["cy"]} '
              f'-> {b["cx"]},{b["cy"]}')
        for r in rows[max(0, i - win):i + 1]:
            print(f'  {r["frame"]:6d} stick {r["x"]:+.2f},{r["y"]:+.2f} (r {math.hypot(r["x"], r["y"]):.2f}) '
                  f'dpad {r["px"]:+d},{r["py"]:+d} fire {r["fire"]} dirs {r["dirs"] or "-":3s} cell {r["cx"]},{r["cy"]}')
    for i in brushes[:20]:
        r = rows[i]
        print(f'brush: frame {r["frame"]} ({r["ms"] / 1000:.1f} s) stick {r["x"]:+.2f},{r["y"]:+.2f} dirs {r["dirs"] or "-"}')


if __name__ == '__main__':
    main()
