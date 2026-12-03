# Super Gridrunner: ST -> Amiga address map

Sources: `st_ram.bin` (ST RAM in play, frame 2600; our hooks' `ILLEGAL` ($4AFC) patches in place at the hook sites)
and `ram.bin` (Amiga RAM right after the decruncher). Method: Musashi linear disassembly of both (`dis68.exe`,
`st.dis` / `am.dis`), instruction skeletons (absolute addresses blanked, branches relative, ILLEGAL = wildcard),
unique 6-instruction anchors extended both ways (`align.py` -> `addrmap.json`: 43,722 ST instructions aligned).
Data variables from the absolute operands of aligned instruction pairs (`varmap.py` -> `varmap.json`, 3,345 ST
addresses; xN = the number of aligned instructions that agree). Every code site below was checked side by side
(`side.py <st> <amiga>`).

The game is the same source reassembled: the code is laid out in blocks at different offsets (amiga - st: $1BA76
most of the game, $17C42 / $14F98 / $1BFEA others), and the Amiga assembler sometimes picks shorter forms
(`subi.w #1` -> `subq.w #1`, 8 -> 6 bytes), so instruction lengths can differ.

## Code sites (gridrunner.cpp)
| ST name | ST | Amiga | Conf. | How verified / notes |
|---|---|---|---|---|
| kDrawObject `cmpi.w #$1D,6(a3)` | $1655E | **$324B6** | high | identical instructions; 6 bytes on both |
| kDrawObjectNext | $16568 | **$324C0** | high | `move.w 2(a3),d0` |
| kDrawObjectSkip (`rts`) | $12C3C | **$2EC2C** | high | the `beq` target at $324BC |
| shots hit at y >= 20 `cmp.w #$14,d1` | $1345E | **$2F438** | high | identical (so the lane threshold is the same) |
| game over (level drop) | $18638 | **$344EC** | high | `move.w #0,$344EA` |
| level drop `subi.w #1,level` | $1864C | **$34500** | high | Amiga `subq.w #1,$5DD22` (6 bytes, ST 8) |
| kBestRead `move.w level,d0` | $1865C | **$3450E** | high | bytes 30 39 00 05 DD 22 (ST kBestExpect 30 39 00 04 8B CE) |
| kBestReadNext | $18662 | **$34514** | high | `move.b $5E6C9,d1` |
| completion path joins | $10222 | **$2C20E** | high | `jmp $34506` (ST `jmp $18654`) |
| completed check `cmpi.w #$40,level` | $1881E | **$346C6** | high | identical |
| level select click code | $11F06 | **$2DEDC** | high | identical, same click coordinates (y $6E-$83, x $65-$81 / $BB-$D7) |
| options click code (`move.b buttons,d0`) | $10A70 | **$2CA62** | high | the Amiga has an extra `bsr $2E24C` before it at $2CA5E; same row coordinates ($50/$5A, $64/$6E, $82/$8C...) |
| frames-per-draw setter `move.w #2,fpd` | $4B2C8 | **$620A4** | high | the only write of `#2` to $646A8 |
| VBL logic | $4B55A | **$62D74** (level-3 handler) | high (by structure) | hardware part differs; see the notes |
| state dispatch table | $12636 | **$2E64C** | high | `movea.l #$2E64C,a0` in the handler |
| play frame loop object set-up | $102C6 | $2C2B2 | high | identical (pointer initialised to 160,100 on both) |

## Code sites (remaster_grid.cpp)
| ST name | ST | Amiga | Conf. | Notes |
|---|---|---|---|---|
| kBegins[0] play `move.w #0,$4D046` | $144DA | **$30452** | high | 8 bytes on both |
| kBegins[1] intro | $18B5A | **$349F8** | high | |
| kBegins[2] in $4CE2A | $4CE30 | **$643A8** | high | |
| the $4CE2A routine | $4CE2A | **$643A2** | high | |
| kEnds[0] play `move.l $54DC2,$4D2E8` (10 b) | $145E2 | **$3055A** `jsr $64386.l` (6 b) | high | DIFFERENT instruction: see "showing a screen" |
| kEnds[1] intro | $18B92 | **$34A30** `jsr $64386.l` | high | after `move.w #$FE0C,(a2)` / `jsr $34AA2` as the ST's |
| kEnds[2] in $4CE2A | $4CE4A | **$643D4** `bsr $64386` (2 b) | high | |
| kCore `movea.l #table,a2` | $4BCE4 | **$634E4** | high | `movea.l #$634C4,a2` |
| kCoreGo | $4BCEA | **$634EA** | high | `move.w (a0),d2` |
| kCoreTable | $4BCD0 | **$634C4** | high | |
| kFromList (return address after the core call) | $4BBA8 | **$6331E** | high | list routine $632F6 (ST $4BB82): `jsr $634E4` at $63318 |
| kFromCentred (return after `bsr list`) | $4BC14 | **$633BA** | high | routine $63390 (ST $4BBFE); the Amiga one also handles type 5 (`cmpi.w #5,(a0)`) |
| restore list routine | $4BC18 | $633BE | high | Amiga: the BLITTER copies from the clean screen ($62CB0), 4 planes $2800 apart |
| kHudFrom / kHudTo | $4CDBA / $4CE04 | **$64312 / $6435C** | high | identical structure (clean screen + 3 screens) |
| type-4 colour handler | $4C206 | **$63AF4** | high | `move.w $75A70,d4` |

## Variables
| ST name | ST | Amiga | Conf. (refs) |
|---|---|---|---|
| kStateVar (game state) | $4B632 | **$62F5C** | high (x23); the state numbers are the same (1 play, 2, 5, 6, 7, 9, 10, 11 pausing, 12 pause) |
| (state + 2) | $4B634 | $62F5E | x4 |
| kPointerX / kPointerY | $54DD0 / $54DD2 | **$6CC62 / $6CC64** | high (x13 / x11) |
| mouse dx / dy bytes | $54DD4 / $54DD6 | $6CC66 / $6CC68 | x3 |
| buttons (latched, read by the screens) | $54DD8 | **$621DC** | x8 (bit 1 = left; raw ones at $6CC6A: bit 1 left, bit 0 right) |
| kFramesPerDraw | $4D2E4 | **$646A8** | high (x2, and the setter) |
| VBL countdown | $54DCE | **$6CC60** | x4 |
| kScreen (screen being drawn) | $54DC2 | **$62CA4** | x11 |
| other two screens | $54DC6 / $54DCA | $62CA8 / $62CAC | x9 / x7 |
| background (clean screen) | $4D042 | **$62CB0** | x28 |
| kShow | $4D2E8 | (none) | the Amiga shows by buffer index $62C38 (0..2) and the copper-list table at $62C3A (3 longs) |
| kMode | $4D046 | **$6460C** | x10 |
| kAllScreens | $4CF30 | **$644D6** | x16 |
| (draw mode 2nd word) | $4D048 | $6460E | x15 |
| kColour | $58054 | **$75A70** | x22 |
| kClipLeft / Right / Top / Bottom | $58044 / $58046 / $5804A / $5804C | **$75A5E / $75A60 / $75A66 / $75A68** | x9 / x9 / x12 / x6 |
| restore lists | $57DAA / $57DAE | $7590C / $75910 (third $75914) | x7 / x5 |
| kNameKeys (a-z!.?- ^_) | $1096E | **$2C978** | byte-identical text; the grid's top differs: ST $50 ($106B4), Amiga **$64** ($2C6CE) |
| kNameBusy1 / kNameBusy2 | $10966 / $105BC | **$2C970 / $2C5DC** | x5 / x6 |
| kLevel | $48BCE | **$5DD22** | x7 |
| best level byte (HISCORES.COW +$215) | $49735 | **$5E6C9** | x2 |
| HISCORES.COW image | $49520 | $5E4B4 | x5 |
| kObjects (15 x $B4) | $46770 | **$5B454** | x9; same set-up code (`move.w #$F,...` count) |
| object count var | $47E06 | $5CAEA | x7 |
| fire direction mode (0..4) | $49130 | **$5E0C4** | x2 + identical cmp #4 / add / tst code |
| lives counter (gridrunner.h) | $12D2A | $2ED06 | x2 |
| manual text (gridrunner.h) | $10EC3 | **$2CEAD** | byte-identical |
| raster table pointer | $4B744 | $62F88 | x5 |
| sound request | $58172 | **$75AF2** | x23 (played by $64D94 = ST $4D994) |
| level-select flags | $4349C / $120B0 / $18636 | $58434 / $2E072 / $344EA | |

## Hardware notes (Amiga)
- Load: AmigaDOS hunk file `s-gridrunner` (one CODE hunk, 116,704 bytes, plus an empty BSS). It copies itself to
  $10000, decrunches (about 61 M cycles, background-colour flicker), and jumps to **$2C08A**. The game then
  occupies about $2C000-$6D000 plus data to $7D000 (chip RAM only, below $80000; stack $80000). Start-up
  ($2C08A): `move #$2700,sr`, DMACON $01E0 off, `$62046` walks the pointer list at $5CB4E (582 sprites) through
  `$61A82` (each type-3 sprite becomes type 5: plane pointers plus an OR-ed mask, in place; buffer from $762FA),
  then `jsr $6CA08`, `$BFD100 = $F7`; `$6208E` sets up the hardware; `$61A78` waits for $64544 to clear.
  It does not relocate itself again.
- Disk: **none after loading.** A trackloader / protection check lives at $6CA14-$6CC50 (motor and step via
  $BFD100, TRK0 / RDY via $BFE001, DSKSYNC $4454, DSKLEN $B778 = read only), but the crack makes `$6CA08` clear
  the result and return at once. No dos.library and no writes: **high scores are not saved on the Amiga.** They
  live in RAM at $5E4B4 (the ST's HISCORES.COW image), so we can save and restore that block ourselves.
- Interrupts ($62152-$621CE): the old $68/$6C are saved; $60-$7C and $14 go to `$6236E` (`rte`); **level 3 ($6C) ->
  $62D74**; INTENA = $C010 (master + **COPER**: the copper list raises it at line $FF via INTREQ $8010; not VERTB);
  then `move #$78FF,sr` at $621CA (supervisor, IPL 0: interrupts on). No level-2 (CIA) interrupt: the keyboard
  is polled.
- Level-3 handler `$62D74` (the ST's VBL $4B55A): INTREQ ack $0010; COP1LC = table[$62C38] (from $62C3A: **this
  is how a finished screen gets shown**, triple-buffered); keyboard poll `$621E0` (CIA-A ICR $BFED01 bit 3, SDR
  $BFEC01, handshake via CRA $BFEE01 $40 / $00); buttons -> $621DC unless $644D4; VBL countdown $6CC60; $62EEC
  cleared; sound request $75AF2 -> `$64D94`; rasters `$62C48` with $62F88; `$63F30`; **mouse `$62E24`**; state
  dispatch via $2E64C[$62F5C]; sound tick `$6507A`; `rte`.
- Mouse `$62E24`: reads **JOY0DAT $DFF00A** and adds the 8-bit counter deltas to X $6CC62 (clamped 0..$62FFA-1 =
  0..318) and Y $6CC64 (clamped 0..$62FFC-1 = 0..254; limits set at $2C0E6: $13F / $FF). Left button = CIA-A PRA
  $BFE001 bit 6 (DDRA set to 3 first); right = POTGOR $DFF016 bit 10; -> $6CC6A (bit 1 left, bit 0 right).
  No joystick (JOY1DAT is never read). $63006 is a leftover ST-style packet handler (unused).
  **For our controls:** write $6CC62 / $6CC64 directly, as the ST hook writes $54DD0 / $54DD2, and keep JOY0DAT
  steady (no counter change) so the game adds nothing.
- Showing a screen: the ST copies the draw pointer to $4D2E8 and its VBL sets the video base. The Amiga's
  `$64386` steps the buffer index $62C38 (0 -> 1 -> 2 -> 0), and the next level-3 interrupt points the copper at
  that buffer's list. So the kEnds hooks become "remaster end of frame, then run `$64386`" at $3055A (jsr, 6 b),
  $34A30 (jsr, 6 b) and $643D4 (bsr, 2 b). kFramesPerDraw ($646A8) still sets how many interrupts the main loop
  waits ($6CC60 countdown), as on the ST.
- Display ($6208E / $620C6): DDFSTRT $38, DDFSTOP $D0 (lores, 320 px), DIWSTRT $2C81, DIWSTOP $2CC1 (**PAL, 256
  lines**), BPLCON1 0, BPL1MOD / BPL2MOD 0, COP1LC $623A4, DMACON $83C0 (copper, bitplanes, blitter; sprites off).
  Copper list $623A4: BPL1-4PT = $4000 / $6800 / $9000 / $B800 (then rewritten per buffer), **BPLCON0 $4000 = 4
  bitplanes (16 colours), not interleaved, planes $2800 apart (40 bytes x 256)**; then it jumps (COP1LC $623EC +
  COPJMP1) into a per-line list (WAIT each line, colour moves) built at run time by `$62C48`: the ST's raster
  gradients. The end: WAIT $FF01, INTREQ $8010 (the level-3 interrupt), WAIT $FFFE.
- **Layout differs from the ST:** the play clip is top $0A / bottom **$D2** (ST $AA), so the playfield is 40 lines
  taller; menus clip to $FF (ST $C7). Click coordinates and the x clip (words 1..$12) are the same.
- Drawing: the background restore (`$633BE`) and sprite paths use the blitter (BLTCON0 $09F0 etc., BLTSIZE
  $DFF058), and setup routines at $61C5A-$61FA4. The core $634E4 still clips in software (same variables).
- Sound: the ST's 3-voice driver re-targeted at Paula. `$6507A` steps 3 voices (structures $650DE, $82 apart,
  `$64DFC`); period = (value & $FFF) / 4 + $7C to AUDxPER; volume (v * 4) & $3F to AUDxVOL ($DFF0A0 + 16n);
  DMACON from $64ED6 / $64F96 / $6506C; requests through $75AF2 -> `$64D94` (ST $58172 -> $4D994). Channel 4 unused.
- Keyboard: polled CIA-A (no interrupt), raw codes decoded at $6221C. Two copies of the poll ($621E0, $64C98).

## Not resolved statically
- The exact per-buffer copper lists (built at run time), and how $64544 / $62D72 / $644D4 are cleared (run it).
- Whether the taller Amiga playfield changes any coordinate the ST hooks use: the lane rule (y < 14 hidden, hits
  at y >= 20) is the same code; the remaster's 200-line screen assumption (st::kScreenH) is not.
