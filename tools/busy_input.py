"""Busy random play for retro8 tests: prints --press arguments (one per line) - random directions held 3..40 frames,
fire pressed often - from frame F0 to F1. Usage: busy_input.py F0 F1 [seed]."""
import random, sys

f0, f1 = int(sys.argv[1]), int(sys.argv[2])
rnd = random.Random(int(sys.argv[3]) if len(sys.argv) > 3 else 7)
f = f0
while f < f1:
    n = rnd.randint(3, 40)
    for d in rnd.choice([[], ["up"], ["down"], ["left"], ["right"], ["up", "left"], ["down", "right"]]):
        print(f"--press={f}:{d}:{n}")
    if rnd.random() < 0.6:
        print(f"--press={f}:b:{rnd.randint(2, n)}")
    f += n
