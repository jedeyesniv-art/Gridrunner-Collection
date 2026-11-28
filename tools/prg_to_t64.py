# prg_to_t64.py <in.prg|in.zip> <out.t64> [NAME] : wraps one program file in a T64 tape image, so VICE loads it through
# the KERNAL (a real LOAD, which sets the end-of-load pointer) instead of injecting it into RAM.
import sys, zipfile

src, out = sys.argv[1], sys.argv[2]
if src.lower().endswith(".zip"):
    z = zipfile.ZipFile(src)
    data = z.read([n for n in z.namelist() if n.lower().endswith(".prg")][0])
else:
    data = open(src, "rb").read()
name = (sys.argv[3] if len(sys.argv) > 3 else "GAME").upper().encode("ascii")[:16].ljust(16, b" ")
start = data[0] | data[1] << 8
body = data[2:]
hdr = bytearray(64)
hdr[0:32] = b"C64S tape image file".ljust(32, b"\0")
hdr[32:34] = (0x0101).to_bytes(2, "little")      # version
hdr[34:36] = (1).to_bytes(2, "little")           # entries
hdr[36:38] = (1).to_bytes(2, "little")           # used
hdr[40:64] = b"GRIDRUNNER COLLECTION".ljust(24, b" ")
ent = bytearray(32)
ent[0] = 1                                        # normal tape file
ent[1] = 0x82                                     # PRG
ent[2:4] = start.to_bytes(2, "little")
ent[4:6] = (start + len(body)).to_bytes(2, "little")
ent[8:12] = (64 + 32).to_bytes(4, "little")
ent[16:32] = name
open(out, "wb").write(bytes(hdr) + bytes(ent) + body)
print(f"{out}: load ${start:04x}-${start + len(body):04x}, {len(body)} bytes")
