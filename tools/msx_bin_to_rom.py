# msx_bin_to_rom.py <game.bin> <out.rom> - an MSX BLOAD binary (FE, load, end, exec header) as a 32 KB cartridge that
# runs on the free C-BIOS (which has no BASIC, so no BLOAD): the cartridge's INIT copies the program to its RAM address
# and jumps to it, as BLOAD "...",R would.
#
# Layout: $4000 "AB" header -> INIT at $4010 (the code below), the part bound for page 2 ($8000-$BFFF) at $4100 in the
# cartridge's page 1, the part bound for page 3 ($C000 up) at $8000 in its page 2. INIT (page 1 = the cartridge, pages
# 2-3 = RAM, as the BIOS leaves them):
#   1. page 2 := the cartridge's slot (ENASLT), copy $8000.. -> $C000.. (page 3, always RAM)
#   2. page 2 := RAM again (page 3's slot), copy $4100.. -> load..$BFFF
#   3. EI, JP exec
# Slots from RSLREG + EXPTBL / SLTTBL, the standard way (expanded slots included).
import struct, sys

RSLREG, ENASLT, EXPTBL = 0x0138, 0x0024, 0xFCC1

src, out = sys.argv[1], sys.argv[2]
b = open(src, 'rb').read()
assert b[0] == 0xFE, 'not a BLOAD binary (no $FE header)'
load, end, exe = struct.unpack('<HHH', b[1:7])
data = b[7:7 + (end - load + 1)]
assert load >= 0x8000, 'program must load at $8000 or above (page 1 is the cartridge)'
split = min(0xC000, load + len(data))
part2 = data[:split - load]             # -> load .. $BFFF (page 2 RAM), stored at $4100
part3 = data[split - load:]             # -> $C000 .. (page 3 RAM), stored at $8000
assert 0x4100 + len(part2) <= 0x8000 and len(part3) <= 0x4000, 'program too big for this layout'

def w(v): return [v & 0xFF, v >> 8]
slot_of_page = lambda rotate: (        # A = ENASLT slot id of the page whose RSLREG bits `rotate` brings to bits 0-1
    [0xCD] + w(RSLREG) + rotate + [0xE6, 0x03, 0x4F, 0x06, 0x00, 0x21] + w(EXPTBL) +
    [0x09, 0x7E, 0xE6, 0x80, 0xB1, 0x4F, 0x23, 0x23, 0x23, 0x23, 0x7E])
code = [0xF3]                                                      # DI
# page 2 := our slot: page 1's slot (RSLREG bits 2-3; SLTTBL bits 2-3 already in place)
code += slot_of_page([0x0F, 0x0F]) + [0xE6, 0x0C, 0xB1, 0x26, 0x80] + [0xCD] + w(ENASLT)
if part3:
    code += [0x21] + w(0x8000) + [0x11] + w(0xC000) + [0x01] + w(len(part3)) + [0xED, 0xB0]   # LDIR
# page 2 := RAM: page 3's slot (RSLREG bits 6-7; SLTTBL bits 6-7 -> 2-3)
code += slot_of_page([0x07, 0x07]) + [0x0F, 0x0F, 0x0F, 0x0F, 0xE6, 0x0C, 0xB1, 0x26, 0x80] + [0xCD] + w(ENASLT)
code += [0x21] + w(0x4100) + [0x11] + w(load) + [0x01] + w(len(part2)) + [0xED, 0xB0]          # LDIR
code += [0xFB, 0xC3] + w(exe)                                                                  # EI, JP exec
assert 0x4010 + len(code) <= 0x4100

rom = bytearray(0x8000)
rom[0:4] = b'AB' + bytes(w(0x4010))
rom[0x10:0x10 + len(code)] = bytes(code)
rom[0x100:0x100 + len(part2)] = part2
rom[0x4000:0x4000 + len(part3)] = part3
open(out, 'wb').write(rom)
print('%s: load $%04X end $%04X exec $%04X -> %s (%d + %d bytes, INIT %d bytes)' % (
    src, load, end, exe, out, len(part2), len(part3), len(code)))
