# content_box.py <name> <img...> - the box (x0 y0 x1 y1, exclusive) of everything drawn over a set of pictures: pixels
# that differ from the picture's commonest colour (its background), unioned over all of them. For working out how
# much of a version's picture is dead space (the "fill" / widescreen crop).
import sys
from collections import Counter
from PIL import Image

name, paths = sys.argv[1], sys.argv[2:]
box = None
for p in paths:
    im = Image.open(p).convert('RGB')
    bg = Counter(im.getdata()).most_common(1)[0][0]
    mask = Image.eval(Image.eval(im, lambda v: v).point(lambda v: v), lambda v: v)
    px = im.load()
    w, h = im.size
    xs = [x for x in range(w) if any(px[x, y] != bg for y in range(0, h))]
    ys = [y for y in range(h) if any(px[x, y] != bg for x in range(0, w))]
    if not xs:
        continue
    b = (min(xs), min(ys), max(xs) + 1, max(ys) + 1)
    box = b if box is None else (min(box[0], b[0]), min(box[1], b[1]), max(box[2], b[2]), max(box[3], b[3]))
print(name, im.size, box, 'content %dx%d' % (box[2] - box[0], box[3] - box[1]) if box else '')
