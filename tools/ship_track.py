# ship_track.py <picdump.raw> <width> <height> <rgb hex> [x0 y0 x1 y1]
# Per picture of a retro8 --picdump (raw XRGB, pictures back to back): the bounding box of the pixels in one colour
# (e.g. Voidrunner C64's green lead ship, 588D43) - prints index, left, top and the step from the last picture.
import sys

path, w, h = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
col = int(sys.argv[4], 16)
box = list(map(int, sys.argv[5:9])) if len(sys.argv) > 8 else [0, 0, w, h]
data = open(path, 'rb').read()
size = w * h * 4
last = None
for k in range(len(data) // size):
    pic = memoryview(data)[k * size:(k + 1) * size].cast('I')
    xs, ys = [], []
    for y in range(box[1], box[3]):
        row = y * w
        for x in range(box[0], box[2]):
            if pic[row + x] & 0xFFFFFF == col:
                xs.append(x)
                ys.append(y)
    if not xs:
        print(k, '-')
        last = None
        continue
    l, t = min(xs), min(ys)
    step = '' if last is None else '%+d,%+d' % (l - last[0], t - last[1])
    print(k, l, t, step)
    last = (l, t)
