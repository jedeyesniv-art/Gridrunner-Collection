# contact_sheet.py <out.png> <cols> <img>... : the pictures on one sheet, each labelled with its file name.
import sys
from PIL import Image, ImageDraw
out, cols, files = sys.argv[1], int(sys.argv[2]), sys.argv[3:]
ims = [Image.open(f).convert("RGB") for f in files]
cw = max(i.width for i in ims) * 2; ch = max(i.height for i in ims) * 2 + 16
rows = (len(ims) + cols - 1) // cols
sheet = Image.new("RGB", (cw * cols, ch * rows), (40, 40, 40))
d = ImageDraw.Draw(sheet)
for k, (f, im) in enumerate(zip(files, ims)):
    x, y = (k % cols) * cw, (k // cols) * ch
    sheet.paste(im.resize((im.width * 2, im.height * 2), Image.NEAREST), (x, y + 16))
    d.text((x + 4, y + 2), f.replace("\\", "/").split("/")[-1], fill=(255, 255, 0))
sheet.save(out)
