# Gridrunner Collection - findings

The detailed record: what each part does, what was measured, and why things are the way they are. Moved here from
CLAUDE.md on 2026-12-01 (CLAUDE.md keeps the rules, layout and an index). Newest work at the end of each section;
sections in the order the work was done.

## 8-bit findings (2026-11-28) - all 7 versions boot, play, save and load states
- Joystick: every Commodore game reads PORT 1 (vice_joyport=1; VIC-20 has only that). VICE reads no pad until the host
  calls retro_set_controller_port_device (lr_host does).
- Atari800's zip support fails ("Error opening"): retro8 unpacks every zip itself to userdata\cache\<id>\.
- Matrix C64: the TOSEC `[a3]` t64 hangs after RUN; we use mwenge's original (reference/matrix/orig/matrix.prg ->
  matrix-c64.prg in the root). Our Gridrunner C64 (4037 bytes) is a packed copy of his 8449-byte original; it plays.
  GR VIC-20, Matrix VIC-20 and Voidrunner C16 are byte-identical to mwenge's originals.
- Matrix C16 is Aaron Liddiment's 1986 Llamasoft conversion (our file has a 1988 "CST" crack header). It needs a
  Plus/4 (64K) and a real LOAD: retro8 wraps the .prg in a T64 (games8 `tape`), since the libretro VICE injects .prg.
- Voidrunner C64 (Voidrunner_C64_EN.zip, VOIDRUNN.T64) reads joystick PORT 2 (the only Commodore one that does).
- ZX Spectrum (2026-11-28, new): Fuse core (third_party/fuse-libretro, ROMs built in, `build_cores.sh fuse`).
  Fuse has need_fullpath = false: lr_host now passes the file's data too (else it boots to the Sinclair screen).
  Ports: Kempston joystick on port 1 (setting zx_joystick: kempston / cursor / sinclair1 / sinclair2), keyboard on
  port 3 (lr_host answers keyboard reads on any port); Fuse's fire is RetroPad A (B = up). TOSEC zip of zips: unzip
  takes "<name>.TZX.zip" as a .tzx.
- Voidrunner ZX boots to its own menu (1 keyboard, 2 Kempston, ... 0 start; KEYBOARD chosen again every time), and
  fire doesn't leave GAME OVER (any key does). games8 pad_keys, read from the game's memory through our Fuse patch
  (llama_fuse_peek, third_party/patches/fuse-libretro): on the release of fire / Start, $8278 == 0 (its menu) types
  "20", $9C0F == $B0 (lives digit "0" = GAME OVER; $B1 on the last life) types Space. Found with retro8 --ramdump
  diffs (menu vs play vs game over; dense samples - sparse ones mistook an animation counter, $A506, for a flag).
  Test the pad's path headless with --fn=F:fire|start (--press bypasses it).
- Speed (2026-11-28, before any 60 fps work): every disassembled game (GR C64 / VIC-20 / Atari, Matrix C64 / VIC-20,
  Voidrunner C16) has a FREE-RUNNING main loop paced by countdown counters, not by vblank: game speed = free CPU
  cycles, so the NTSC models (vice_c64_model "C64 NTSC auto", "VIC20 NTSC", "C16 NTSC" / "PLUS4 NTSC",
  atari800_ntscpal NTSC) give a real 60 Hz picture (all but two versions play - see pal_only). Speed: C64 ~+3-5%
  (GR C64 measured 51 passes/frame PAL vs 45 NTSC), VIC-20 -7.7% (clock 1.108 -> 1.023 MHz; xvic gives no peek),
  C16 ~-5-8% (TED single-clocks more of the frame). GR C64 + VIC-20 are HES (US NTSC) releases. NTSC VICE pictures
  have another aspect (C64 1.166). ZX: no 60 Hz model in Fuse. Tools: --framelog, logs/perf.
- Setting `video` (ntsc default / pal, menu PICTURE, applies on Restart the game; native c64lite has NTSC timing too:
  263 x 65 cycles, KERNAL IRQ 17046). games8 `pal_only`: Matrix C16 (fire never leaves the title on NTSC) and
  Voidrunner C64 (its raster IRQ chain $5C14 - 51 IRQs 3 lines apart, then the frame's work: sound $6C09, colours,
  joystick $DC00 -> $5FBA - runs every OTHER frame on NTSC: bars blink at 30 Hz). Voidrunner C16 works on NTSC but its
  once-a-frame IRQ work (sound, colour cycling) runs 20% faster there.
- Voidrunner C64 (our disassembly from a RAM dump, tools/dis6502.py): no sprites, no fine scroll - all character
  cells, as the C16. Free-running main loop $6350 (JSR $677E ships every $40 passes, $68D8 bullets every $18, $47B6
  enemies $30 / $FF, $506F colours $C0; $4F02 = the life is over); ~42-48 passes a PAL frame: the ships step a cell
  every ~1.5 frames (uneven 1 / 2 frame gaps), bullets 1-2 cells a frame.
## Native ports (emulation++, owner 2026-11-28) - Gridrunner C64 first
- Route: the game's own 6502 code on OUR core (src/native/m6502: passes Klaus Dormann's functional test, build\
  m6502_test.exe logs\m6502\6502_functional_test.bin) in a minimal machine (src/native/c64lite: 64K, KERNAL calls
  as RTS stubs, joystick $DC00 / $DC01 (+ mirrors), $C5 key byte from our keyboard, SID writes recorded, picture drawn
  from screen / colour RAM + the game's charset). A second backend inside retro8.exe (emu:: in retro8_main.cpp), so
  menu / CRT / states / pad / launcher all apply; games8 Version::native. Version gridrunner_c64_native runs
  gridrunner-c64.prg = mwenge's orig/gridrunner.prg (8449 bytes, relocator at $080D -> $8000; "(c) 1982 HES").
- Timing = CPU time (Gridrunner runs flat out): 19656 cycles a PAL frame - 25 x 40 bad-line cycles - the KERNAL
  timer IRQ's time (every 16421 cycles while I is clear; 281 cycles each - we don't run it, we charge it). Measured
  with --trace against VICE x64sc running the same prg (fire at frame 1000 in both): the droid train's 443 moves line
  up to a constant 1-2 frames (the fire press's latency), no drift over 1500 frames. Without the IRQ charge native
  ran 1.8% fast.
- Sound: reSID (third_party/resid, GPL-2, from VICE 3.10, unmodified; the classic filter.cc - filter8580new is the
  alternative and both can't link) as a 6581, SAMPLE_RESAMPLE to 48 kHz. SID writes are stamped with the CPU cycle
  and placed at their share of the frame's real 19656 cycles (the CPU only had ~18320 of them), so the rhythm is
  real time. Output x0.74 = VICE's level (measured: the emulated version was 1.35x quieter). Save states re-write the
  registers (envelopes restart). Checked: frame-by-frame loudness follows VICE's recording of the same inputs.
- retro8 --trace=F0:F1:<hex addrs>:<csv> (headless): bytes every frame (native, Fuse peek, or the core's system RAM -
  VICE exposes the 64K).

- tools/get_third_party.sh pins every fetched source (and the references) and applies our patches.
- reference/*/orig/ hold original game binaries (gridrunner.xex, Llamasoft1.d64, ...): keep them out of git.
- Smooth look (2026-11-28): src/native/gr64_view - c64lite runs each frame's CPU time in 256-cycle slices and tells an
  observer its clock (frames, fractional); gr64_view reads each moving thing's cell from the game's variables (ship
  $0B/$0C, bullet $10/$11, zappers $15 / $16, laser head $1B/$1A while $18 = $FF, droids $1100/$1200 1..$24, bombs'
  screen pointers $1000/$1020 1..$18), time-stamps each step, and draws at display time: the screen with those cells
  given back grid ($00 orange) / space (zapper lanes), each thing's own screen character on top gliding over its last
  step interval (jumps > 1 cell are placed at once). retro8 draws the moment `alpha` through the last frame run on
  every present (emu::Picture). Setting look = smooth / original (menu PICTURE, native only). Test: --glide=F:N:prefix
  (one per run), tools/strip.py to stack crops.
- Fill the screen (2026-11-28): setting fill = zoom (default) / off (menu PICTURE; NEVER stretch - owner). Zoom takes the
  core's borderless picture (vice_crop maximum, fuse border none) and cut the game's screen out of it where the
  picture has more, shape kept - per version the game's own area (games8::FillBox, measured with tools/content_box.py
  over boot-to-attract and played runs, PAL and NTSC: GR / Matrix C64 320x184 (the rows below the bottom zapper are
  never used), native the same at 32,36, GR VIC-20 352x168 + 16 black on the right
  (balancing the zapper lane) + 5 top and bottom = 368x178 at 0,-5 (owner), GR Atari 320x176 at 8,24; the rest use all). Measured (tools/content_box.py over gameplay): the borderless pictures are nearly all game - the dead
  space was the border and the 4:3-ish shape.
- FIXED (third_party/patches/vice-libretro): loading a VIC-20 state saved later in the run than the running machine
  hung xvic. The snapshot's register restore ran the sound with the clock millions of cycles behind; vic20sound.c
  filled the buffer, then carried the whole remainder in leftover_cycles, the next samples_to_do went negative and
  vic_sound_clock() spun on it as a huge unsigned count (found with a DEBUG=1 core + gdb attach). Only a sub-sample
  remainder is carried now. (A 10-frame fire press can miss Matrix VIC-20's title poll - use 30.)
- Loads during VICE's autostart (from "AUTOSTART: Autodetecting" to "Done." / "Turned off.", lr::Starting()) are
  refused ("The game is still starting"): xvic hangs, x64sc's game freezes (no IRQs). Tape versions (Voidrunner C64,
  Matrix C16) autostart for 700+ frames. Scripted tests: --loadstate after that.
- Shape: PAL pixel shape for every version whatever the video standard (owner 2026-11-28): vice_aspect_ratio = pal
  (VICE's NTSC pixels would make the C64 picture 1.20 wide instead of 1.50). Atari800 is always 4:3; native is PAL.
- Frame pacing (2026-11-28): retro8 --timing=<csv> (window: per present - interval, frames run, emulation and
  SDL_RenderPresent time, alpha, audio queued ms; headless: emulation per frame) + tools/pacing.py. GR VIC-20 on the
  owner's 120 Hz: emulation is ~0.13 ms a frame (no spikes); the timer pacing beat against vsync - a frame shown 1 or 3
  refreshes instead of 2 every ~0.44 s (the "frametime spikes"); missed vsyncs were inside SDL_RenderPresent (the
  compositor, windowed). Now display-locked when refresh / fps is within 1% of a whole N (NTSC 60.285 / 59.83 / 59.92
  on 60 / 120 / 240 Hz): one frame per N refreshes counted from the presents (missed ones included), game at refresh/N
  (0.5% slow), sound resampled to match (SDL_SetAudioStreamFrequencyRatio + a +-0.3% nudge toward 50 ms queued, and
  a silence top-up when nearly dry). 60 s test: every frame exactly 2 refreshes. Otherwise (PAL on 60 / 120, 144 Hz)
  the old timer: PAL 50 on 120 Hz is an unavoidable 2-3 cadence.
- Input lag (2026-12-02, owner wants a "true analog feel" on Voidrunner C16): setting input_lag = low (default; menu
  CONTROLS), every retro8 version, display-locked only. Measured (--timing, windowed, 120 Hz): the loop's work is
  ~0.9 ms, then it sat ~7.6 ms in SDL_RenderPresent - the controls read 8.3 ms before the present returned. Now the
  loop sleeps first (SDL_DelayPrecise to last present's return + period - work (max-tracking, easing down) - margin)
  -> read-to-present 3.5 ms (60 Hz: ~13 ms gained). Misses: 9 vs 7 with normal in 20 s of play - the compositor
  drops the odd refresh windowed either way, so the margin (2 ms) widens 1 ms only on two misses within 0.5 s with
  the work short, and narrows 0.25 ms after 5 s clean. Plus SDL_SetGPUAllowedFramesInFlight 1 (default 2: a drawn
  frame could wait behind another - not measurable without a camera). Emulation unchanged (the picture was already
  the frame just run: at 60 Hz alpha 1 = its end; 120 Hz: mid-frame then end). Deck (gamescope / Vulkan) untested.
- Input lag on every display (2026-12-02, owner: "we shouldn't only optimise for my setup" - the Deck OLED is 90 Hz,
  many users 60). (1) The late read also with the timer's pacing (unlocked: 90 / 144 Hz, PAL versions): vsync's
  present still returns at the refresh. retro8 --fake-hz=N (window tests: vsync off, the present held to an N Hz
  grid) - every version tried at 120 and fake 90: read-to-present 3.1-4.0 ms, no misses but the intro skip's.
  (2) Voidrunner C16 / C64 direct control: every picture answers the stick, not only those a frame ran for (120 Hz:
  every other one used a reading a refresh old; 90 Hz: frames on an uneven 1-2 refresh cadence). Per picture
  retro8 reads the stick (LivePilot: as ReadPad + SetPilot) -> view SetLive(vx, vy, lead), lead = 1 - fps / refresh
  (60 Hz 0, 90 Hz 1/3, 120 Hz 1/2; picdump N: 1 - 1/N): the lead ship drawn at its moment + lead, past the last pass
  predicted as that stick steers the pilot's state (Pilot::full = cells a frame at full push; Steer / Move shared with
  the pass) - over the usual gap only (<= lead + 0.6 frame: past it, a death / level, drawn as it stopped - first
  version wandered with the stick while the game was out of its loop: 92 unasked reversals). Let go: the pass stops
  at the cell past where the pictures had drawn it (pos + share x full x lead; the one before was a step back: a
  release seen a picture late). Measured, 6000 frames random analog play, unasked reversals: C16 60 Hz 2, 120 Hz 7,
  180 Hz 10 (normal: 5); C64 120 Hz 17 vs 16, 180 Hz 25 vs 14 (small, ~1-2 px; one big at a new life) - 144 Hz+ may
  show the odd takeback. Windows at 120 / fake 90: speed and its spread (jitter) as normal (12 / 7 %), no backward
  steps. The C64 keeps its feel (let-go at its own speed, no axis easing); input_lag = normal = all as before.
- VIC-20 Gridrunner versions (2026-11-28): our tape GRIDRUNN.PRG ($1001, title "(C)1982JCM") = mwenge's original =
  the owner's download "Gridrunner.prg". The owner's "Gridrunner (1).prg" is the HES CARTRIDGE (4 KB at $A000,
  "A0CBM"; title "BY JEFF MINTER! (C) 1982 H.E.S. PRESS FIRE TO BEGIN"): the same program assembled at $A000 - 94%
  identical once relocated, differing in start-up, the title, a dozen small patches and 512 more bytes. Version
  gridrunner_vic20_cart (gridrunner-vic20-cart.prg; vice-libretro attaches a $A000 .prg as -cartA). The "BY YAK" VIC
  mode in iOS Gridrunner and Gridrunner Revolution is Jeff's REMAKE inside those games (strings "^71982 YAK  PRESS
  FIRE TO BEGIN", "[C] 1982 Y_A_K_", "The lovely VIC-20 Mode!"; original characters redrawn as PNG art, sampled
  .wav effects), not an emulation: no 16-byte run of either VIC program (or the C64 / Atari ones) is in either game.
  Owner: keep the cartridge, drop the tape version (it starts at once and feels better) - "Gridrunner (VIC-20)" is
  now gridrunner_vic20_cart.
- Stick curve (2026-11-28, owner: "apply to all games"): src/stick.{h,cpp}, shared. The 8-bit games read a digital
  joystick, so speed is timing: push -> speed by a round dead zone (stick_inner 0.24 - owner) and (push past it)^curve
  (stick_curve 3 - owner, adjustable 1..5 - full at 0.92); each axis pulsed on its own (square-mapped: full diagonals hold both) - a pulse
  spends 1 budget a held frame, budget comes in at |speed| a frame, so full push holds throughout (the game's top
  speed, unchanged) and a light push holds a matching share. A push from rest pulses at once, a started pulse finishes
  after the stick is let go. games8::PlayerPos (the player's column / row bytes, where known): a pulse ends when the
  game has moved on that axis (exactly one step a pulse, capped at 2 x StickPulse); else it runs StickPulse frames
  (4 - a nudge is then 0-2 steps). GR C64 (VICE + native, $0B/$0C): nudge = 1 cell every time the ship is alive;
  cells/s by push 0.25 0.4, 0.35 2.3, 0.5 ~6, 0.7 ~15, 1.0 18.6-19.6 (as before). The d-pad stays full speed.
  Test: retro8 --stick=F:x,y[:len]. Other versions: add their PlayerPos as each is worked on.
- Native VIC-20 (2026-11-29, owner: "a key game - the first version"): gridrunner_vic20_native runs the HES cartridge
  (gridrunner-vic20-cart.prg) on m6502 in src/native/vic20lite - unlike c64lite, with the machine's REAL ROMs (VICE's
  kernal 901486-06 NTSC / -07 PAL, basic, chargen; CMake copies them to build/roms/vic20 - ship that folder): the
  KERNAL's reset starts the cart ("A0CBM") and its VIA 2 timer IRQ runs for real, so no IRQ cost to measure. VIC-I
  steals no cycles: a frame is all CPU (PAL 71 x 312 = 22152 at 1108405 Hz, NTSC 65 x 261 = 16965 at 1022727). Two
  6522s (ports, T1 free-run / one-shot, T2, IFR / IER; VIA 2 -> IRQ, VIA 1 -> NMI), keyboard matrix (PB columns, PA
  rows; joystick right = PB7, the rest VIA 1 PA2-5). Picture: 22 x 23 text (multicolour, reverse) from $9005 / $9002,
  VIC pixels 2 wide (352 x 184 as VICE's) in a 416 x 232 frame at 32,24; palette = xvic's, measured per standard.
  Sound: src/native/vicsound = VICE's vic20sound.c model (GPL-2), clocked to each register write; level = VICE's
  (RMS equal, x1). Checked against xvic with --trace (xvic exposes 32K RAM - CanPeek takes >= 8K now): zapper moves
  on the same frames, ~1 frame per 2000 drift (native a hair fast), NTSC and PAL. Ship cell: $08 X / $07 Y (both VIC
  versions' PlayerPos). retro8's emu:: picks the native machine by system (emu::Native table: kC64 / kVic20, each
  with its renderer).
- Smooth look for the VIC-20 (2026-11-29): src/native/gr20_view, the glide machinery shared with gr64_view in
  src/native/glide.h (the C64's --glide pictures byte-identical after the move). Cells from the cart's RAM (= the tape
  disassembly's layout): ship $08/$07, bullet pointer $0C/$0D while $0B, left zapper row $11 (column 0), bottom zapper
  column $12 (row 20), laser head $18 on row $13 (while != 0), droids 3-byte records at $1000 + 3k (pointer lo / hi,
  direction; k = 1..$28), bombs 8 pointers at $30 + 2k (hi 0: none). Screen $1E00, 22 columns; vacated cells drawn as
  grid ($00, colour 2) or space in the lanes. Checked with --glide and --ramdump (a scripted player that dodges and
  fires gets pods and bombs; one standing still dies to the laser).
- Run-ahead (2026-11-29, owner: the glide lag "fairly pronounced"): native versions, setting run_ahead 0..5 (default 3 -
  owner, menu PICTURE). After the real frames, emu::MakeAhead (lazily, on the next Picture) snapshots the machine raw
  (c64lite / vic20lite Snapshot / Restore: state + clock, no sound reset) and the renderer's tracks, runs N quiet
  frames (SetQuiet: no SID / VIC sound work) with the controls held, keeps that copy and puts the real one back; each
  present swaps the copy in only to draw. Checked: game traces and sound byte-identical with run-ahead 4 vs 0 (both
  machines); original look with run-ahead 3 at frame F == plain at F + 3; VIC-20 ship press -> a whole cell moved:
  4 frames (0), 3 (1), 2 (2), 1 (3), 0 (4).
- Grid stick (2026-11-29, owner: nudges took an extra step or wiggled diagonally; wants "click into a cell
  accurately" and "fast 8-way, stop on a dime"). Cause: the two axes pulsed on their own - an off-axis nudge started a
  pulse on both (a diagonal step; near the zapper lane the game rejects the whole diagonal, so nothing moved), and a
  push of a few frames had budget for a second pulse; run-ahead held the pulse in its copy (a phantom step, then back).
  Now stick::GridStick for versions with a PlayerPos (GR C64 + VIC-20): light push (stick_inner .. stick_fast 0.8) =
  PRECISE: a flick from rest = exactly one cell (held until the cell changes, cap 8 frames), 8-way with narrow (15 deg)
  diagonals + 8 deg hysteresis; held: repeat after 15 frames, every 16 .. 5 frames by (push share)^stick_curve. Hard
  push = FAST: 8 equal sectors held, released = no more steps; letting go through the light zone (repeat pause) or a
  bounce past centre (a step from rest needs 2 rest frames) starts nothing. D-pad press = a cell, held = full speed.
  The run-ahead copy runs the same controller (CtrlSave / CtrlAheadButtons / CtrlRestore) on its own memory: the
  preview after a nudge == the game 3 frames later. Tests: --stick, --dpad=F:dx,dy[:len] (through the controller);
  VIC-20 ship can't go above row 13 (the game's own limit) - test mid-grid (up 12 frames first). run_ahead default 3
  (owner).
- Grid stick on every Gridrunner / Matrix version (2026-11-29, owner; Voidrunner keeps the pulse scheme - "a different
  movement feel"). PlayerPos: GR Atari previousX/YPosition $81/$82; Matrix C64 + VIC-20 previousShipX/YPosition
  $0A/$0B (same layout in both disassemblies; the ship steps a cell at a time from timed joystick reads - the
  sideways half-cell is only drawn); Matrix C16 (no disassembly) $16 X / $17 Y, found by tracing $0000-$03FF while
  pushing left then up (the bytes that only fall while their direction is held). Same test script on each (off-axis
  nudges, hard push, light hold, d-pad taps): one straight step a nudge, top speed and stop, repeats, a cell a tap.
  Matrix C16's play starts ~1000 frames after fire at 1200 (tape) - test from ~2200.
- Run-ahead snaps eased (2026-11-29, owner: "everything snapping back every now and then ... uncanny"). Cause: a
  prediction made with the controls held is replaced when they change (let go, reverse): the ship (and bullet) jumped
  to the new prediction - measured with retro8 --picdump=F0:F1:N:<file> (every picture a 120 Hz display shows, raw
  XRGB; logs/jump.py-style analysis): busy random input, run-ahead 3: 14% of pictures mispredicted (ship rows only;
  zappers never), 12 ship jumps up to 14 px in 6.7 s, none at run-ahead 0. Now glide::Shown per object: when a new
  prediction arrives (emu::MakeAhead -> view Reconcile(old tracks)) the old-minus-new place at the clock last drawn
  becomes an offset decaying with tau 2 frames (kCorrectionTau); > 20 px (kMaxCorrection - a reversal differs by up to
  2 cells) snaps. After: no jump > 4 px left but deaths / new lives (also at run-ahead 0); game traces identical.
  A bullet that a prediction fired and the game didn't still just vanishes.
- Smooth look sampled at the main loop (2026-11-29, owner: "my shots will sometimes move a grid over for a frame").
  Cause (run-ahead or not): the renderers read the game's variables every 256 cycles - mid-routine. GR VIC-20 moves a
  shot up a row with 22 DECs of its pointer (a sample mid-loop = the same row, some columns left: drawn there for one
  picture); positions are written X then Y. Now c64lite / vic20lite SetObserver(fn, sync_pc): called only when the
  CPU reaches the top of the game's main loop (VIC-20 cart $A208: 9 JSRs, JMP $AF57 -> JSR $AF2C, JMP $A208; C64
  MainGameLoop $8393 - found by pattern in the relocated RAM; the $9393 copy is the loader's). Busy random input
  (seed 7): shot sideways moves in flight 59 -> 0 at run-ahead 0. Left at run-ahead 3: a shot fired while the
  prediction had the ship a column off is eased across (9 pictures) - run-ahead's own limit. Game traces unchanged.
- Zappers lead (2026-11-29, owner: "a couple of frames of lag when the big laser fires"). Not the game: it fires the
  vertical laser the moment the bottom zapper steps into a column, but the glide brought the zapper in over the next
  step (14 frames on the VIC-20) - measured: laser in column 10 at frame 1027, zapper drawn a whole cell behind
  (reached column 10 at ~1033). glide::Lead (the lane's cells): steady one-way movers glide from their cell toward
  the next one, arriving as the game moves them (wraps placed at once, no lead past the lane's end). Used for both
  zappers in gr20_view (left rows 2..19, bottom columns 1..21) and gr64_view (rows 3..21, columns 1..38). After: the
  zapper is drawn exactly in the laser's column when it fires (run-ahead 0 and 3).
- GR VIC-20 cart crop (2026-11-29, owner: "cropped incorrectly and shifted too far to the left"). The HES cart, on
  fire at the title, runs LDA #$03 / STA $9000 ($AE01, then JMP $A100): the VIC's horizontal origin from the
  KERNAL's 5 (NTSC) / 12 (PAL) to 3 - the play screen one column left (NTSC) of VICE's fixed borderless window: the
  left zapper's lane was cut, border on the right. Now games8::FillBorder: VICE keeps a border for it (NTSC "small"
  396 x 220, PAL "disabled" 448 x 284) and FillBox (now per picture size) boxes the play screen (found by matching the
  banner + grid rows against the native picture): NTSC screen at 6,18 (title at 22,18 - a column right, as on a TV);
  PAL: the $9000 value is patched to $0A (12 - 2, the NTSC shift; owner): games8::CartFixes {$AE02: NTSC $03, PAL
  $0A}, written into VICE's attached cart ROM by our vice-libretro patch 0002 (llama_vic20_cart_poke, exported via
  link.T llama_*) before every frame (idempotent; VICE may re-attach the cart after a restart / model change; 0 =
  no cart yet). PAL play screen now at 32,48 (title 48,48). vic20lite ignores $9000 (title and play in one place,
  like the NTSC play view).
- Laser slowdown (2026-11-29, owner: "still a moment of lag when the laser fires"). The ORIGINAL slows down: the
  cart's DrawLasers ($A445, JMP from $A43C) redraws the 17-cell vertical beam (each cell's address by a 22-a-row add
  loop) for every cell the horizontal head moves - main-loop passes ($09 counts down 1 a pass) ~75 a frame normally,
  ~37 through a sweep, some frames 1-7: ship and droids stop and lurch; each sweep costs 5-9 frames of game time.
  Same numbers in VICE. Enhanced: vic20lite::SetFreeRoutine(pc) - from the CPU reaching pc until the stack rises above
  its level there (the caller's RTS), the CPU runs but machine time stands still (frame budget, VIA timers, sound all
  run on Now() = cycles - free_total; cap 4 frames). games8::NativeFreeRoutine, setting laser_slowdown = removed
  (default) / original (menu PICTURE "Laser slowdown"). Checked: through sweeps ~71 passes a frame (min 34) vs 36
  (min 1); each variable's value sequence identical to the original's (laser rows, zappers, droids, lives) - the same
  game, evenly paced; audio length unchanged. A sweep now takes ~4 frames instead of ~9 of real time.
- Ship motion (2026-11-29, owner: smooth "a little too smooth", stops / nudges "bouncy"; wants it "clicky/steppy"):
  setting ship_motion = steps (default, experiment) / smooth (menu PICTURE): steps draws the ship in the cell its last
  step before the drawn moment landed in (glide::CellAt), no easing; every other thing still glides. Both views
  (gr20 / gr64). Busy random input (seed 7), run-ahead 3: the ship on a cell in every picture; 5 out-and-back steps
  in 6.7 s - all mispredictions (none at run-ahead 0): a step shown, then clicked back. laser_slowdown default
  removed (owner).
- Ship run-ahead (2026-11-29, owner: steps "really good" but run-ahead 3 "very glitchy with the mini step backs";
  off felt "pretty good"): setting ship_ahead (default 1, 0..run_ahead, menu PICTURE "Run-ahead for the ship").
  MakeAhead snapshots the renderer's tracks after ship_ahead frames (g_ship_view; 0 = the real ones); Picture hands
  them to view SetShipFrom(tracks, run_ahead - ship_ahead) - the ship drawn from that track at that much earlier,
  every ship character ($07) on the deeper screen hidden (the game draws the ship into its next cell mid-pass, before
  the main-loop read: the raw character showed the deeper prediction - found as a click-back at ship_ahead 0).
  Busy input (seed 7), steps: click-backs 5 (ship 3) -> 2 (ship 1) -> 0 (ship 0 = run-ahead off); one ship always.
- Ship drawing outside the main loop (2026-12-11, GitHub issues 1-4, a player's reports, all with the smooth look):
  the tracks are read at the main loop's top, which doesn't run through a death, a new grid / level's start or the
  title - they keep the old place, still "live", while the game draws its explosion and the new ship. Fixed:
  (1) Gridrunner C64: the HUD's lives counter is ship character $07 too - hidden (as grid: a "+") and taken as the
  ship (drawn on the level screens); now only the ship's own area (columns 1..38, rows 3..21; VIC-20 the same).
  (2) Gridrunner C64 / VIC-20 / Atari: the ship drawn from the shallower track whenever ship run-ahead was on, even
  stale - the new ship hidden, the old place drawn (Atari: ~50 frames at the death spot). Now only while the drawn
  track is within 3 cells of it (glide::Near) and a ship character is within a cell of the drawn track; else the
  screen as the game drew it. (3) Matrix: the same Near check (a new grid: 2 frames back at the old place).
  (4) Voidrunner C64 / C16: every ship drawn while its track was live - over the explosion, the formation's arrival
  and the title; now each only with a ship character within a cell of its track (only those hidden), and the
  shallower ship only while Near. Checked with busy input + per-picture logs: the fallbacks happen only in those
  windows (and where the original blanks the ships itself); in play the ship is drawn as before.
- Pass clock (2026-11-29, owner: "tiny timing glitches in movement and the enemy positions"; rewrite vs polish ->
  polish first). GR VIC-20 has no clock: everything steps by main-loop passes, and a pass costs what its work costs:
  measured over 5000 busy frames (laser free) 216 cycles median, 228 mean, 1% > 900, some 3,600 - 14,000; 74 passes
  an NTSC frame, 97 PAL. vic20lite::SetPassClock(pc, cycles): machine time g.mt (VIAs, sound, frame budget) follows
  the CPU inside a pass until the share is used, waits there, and a new pass (CPU at pc) tops it up to exactly the
  share; no pass for kPassOut = 16000 CPU cycles = out of the loop (title, explosion, level change): real cycles until
  it's back. games8::NativePassClock {$A208, 228}; setting pace = even (default) / original (menu PICTURE "Pace");
  even always keeps the laser redraw free. Results (even vs original): passes / frame in play 74 or 75 (was 69-81 and
  dips), first droid's step interval spread 3.4% -> 0.2% (sub-frame step times from the renderer), bottom zapper 2.1%
  -> 1.7% (its own logic: a counter shared with the ship), audio length equal; laser / zappers / droid count / lives
  sequences identical. Droid entry cells differ: the game draws them from the jiffy clock $A2, which ticks on machine
  time - as a real VIC-20 differs run to run.
- Droids leading TRIED AND DROPPED (2026-11-29, owner: "the droids now appear to dodge our shots ... it felt better
  before"). Gliding droids ahead to their next cell (body: the cell of the segment in front; head: its direction
  mode, drop on a non-grid target - 98% of steps landed where they glided) put them a step ahead of where a shot meets
  them: a shot hits the cell the game has, which the drawn droid has already left. Droids trail (glide from their
  last cell) - keep it. (The zappers lead: they fire, they don't get hit.)
- Native Matrix VIC-20 (2026-11-29): matrix_vic20_native runs matrix.prg (from matrix-vic20.zip; $1201, SYS 8192) in
  vic20lite, now with: the 8K expansion at $2000-$3FFF (fitted for a $1201 program; the VIC doesn't see it), BASIC
  programs (boot the real ROMs; at BASIC's MAIN $C480 the .prg goes into RAM, $2D/$2F/$31 set to its end, "RUN\r"
  into the keyboard buffer), and the raster ($9004 = line >> 1, $9003 bit 7 = line & 1, from machine time - Matrix
  waits for line $7F and takes randomness from it). State grew (RAM 16K): earlier native VIC-20 states won't load.
  Checked against xvic: bottom zapper 17.559 vs 17.574 frames a step (NTSC), 13.195 vs 13.199 (PAL); game sound RMS
  equal; a save state reloads to an identical picture. MainGameLoop $2343 (7 JSRs); everything steps by passes
  (ship + zappers on frameControlCounter $0E, 256 passes round - the joystick is read once a round, ~3.8 frames).
  Laser slowdown as GR: b2683 ($2683, inside AnimateCamelsAndLaserZaps) redraws the vertical beam every head step and
  the last one scans the grid: frames down to 9-16 passes (normal ~67) - free routine $2683. Pass clock {$2343, 254}
  (mean over 5300 busy frames, laser free; median 235; NTSC 66.7 / PAL 87 passes a frame): even pace 66-67 every
  frame (original 50-72). Raster randomness means even / original play different games (as runs on a real VIC-20).
  retro8 --passlog=<pc>:<csv> (each pass's CPU cycles), tools/busy_input.py F0 F1 [seed] (random --press args).
- mx20_view (smooth look, Matrix; now mx_view - both machines): Matrix draws HALF-cell steps itself with half-character pairs (ship sideways $0B/$0C,
  zappers $3A-$3D, cameloids $5F/$60/$62/$63; the bullet alternates $09 high / $08 low in the cell above). Bullet and
  zappers are tracked in half cells (glide units x 4 px): halves hidden, the whole character drawn at the glide.
  Zappers lead (lanes h 6..43 / 2..41), the rest trail; ship in steps by default. Variables: see
  mx20_view.h. Checked with --picdump: zapper 1 VIC px every ~4 pictures (original 4 px jumps), bullet ~2.8 px a
  picture (original 8 px jumps, uneven); run-ahead 3 + ship 1: click-backs 4 -> 5 (busy input), no multi-cell jumps.
  Snitch and deflexors, deflected bullets are drawn as the game draws them.
- Matrix ship half slide (2026-11-29, owner: "accuracy of feel wherever possible, just better"): steps mode moves the
  ship sideways as the original does - 4 px (its half characters are the ship glyph moved 4 px) for 128 passes, then
  the whole cell (mx20_view ShipStepAt; diagonals too, up / down whole). --picdump vs look=original, run-ahead 0: the
  same 4 px positions, each within 1 picture of the original's; run-ahead 3: click-backs 3, no jumps.
- Native Matrix C64 (2026-11-29): matrix_c64_native runs matrix-c64.prg (a cracker's relocator at SYS 2088 unpacks
  it) in c64lite. MainGameLoop $83C4 (the disassembly's addresses are the running ones); laser redraw b86DF free;
  the C64 version DECs frameControlCounter twice a pass: a ship / zapper round is 128 passes, the half step 64.
- c64lite is a REAL C64 now (2026-11-29, owner: Matrix C64 felt "breakneck"). Cause found: joystick port 1 shares
  CIA 1 port B with the keyboard rows - a held stick reads as keys in every column the KERNAL's IRQ scans ($C5 = 50
  holding left, 60 fire; the buffer fills), and that IRQ then costs ~1,750-2,150 cycles instead of ~220: on real
  hardware (and VICE) the game slows ~18% while you play (Matrix PAL 105 -> 86 passes a frame). The old c64lite
  (KERNAL calls as RTS stubs, a flat 281-cycle IRQ charge) never slowed: Matrix ran ~30% fast in play. Now: the real
  ROMs (build/roms/c64: kernal-901227-03, basic-901226-01, chargen-901225-01 - ship that folder), $01 banking, CIA 1
  (timers A / B, ICR, keyboard matrix + both joysticks as pins - port 1 on the rows, port 2 on the columns), CIA 2
  (port A = VIC bank; its IRQ -> NMI), VIC raster + compare flag ($D019 bit 0 - the KERNAL's PAL/NTSC test at $FF5E),
  CIAs ticked at frame_cycles / CPU cycles of machine time. Load boots, puts the .prg in at BASIC MAIN $A480, types
  RUN, and warps (silent) until the start-up colours are gone - the game shows from frame 0. RAM all zeros.
  Pass clock: the IRQs' time is left OUT of the pass share (real time: it varies with the controls - the slowdown is
  the machine's); --passlog counts only the game's own cycles (no IRQ, no free routine). Matrix C64 {$83C4, 188}
  (busy play; median 171). Checked against VICE x64sc on THE SAME .prg (pass the file: retro8 --game=gridrunner_c64
  gridrunner-c64.prg - the emulated version's gridrunner-c64.zip is a different, faster packed build): Matrix PAL
  passes idle 105.3 / held 86.4 vs 104.9 / 86.5, identical $C5 / $028D / $C6 / $CB; NTSC held matches except
  laser sweeps (laser_slowdown removed natively); Gridrunner PAL left / right 2.944 / 2.941 frames a cell = VICE
  exactly, NTSC 3.611 both, idle droids 475 vs 473 moves. Even pace vs original, stick held: 87.9 vs 86.3 (PAL),
  76.1 vs 75.2 (NTSC) passes a frame, ship speed equal. States exact; native C64 states from before won't load.
- mx_view (src/native/mx_view.*): one Matrix renderer, a Config per machine (screen, grid's last column 20 / 38,
  main loop, pass cycles, half-step passes, grid colour 2 / 6, the machine's calls); mx20view::Install /
  mx64view::Install pick it, the rest is mxview::. VIC-20 pictures byte-identical after the move.
- Native Voidrunner C64 (2026-11-29, owner: "smooth and legible" the priority): voidrunner_c64_native runs the tape's
  program (Voidrunner_C64_EN.zip -> VOIDRUNN.T64; c64lite reads a T64's first program) on the real-ROM c64lite,
  joystick port 2, PAL only. Speed = VICE: 36.55 vs 36.39 main-loop passes a frame over 5,400 busy frames.
  c64lite now: VIC raster IRQs (the compare fires when the raster PASSES the line - the pass clock's top-ups jump
  lines; landing-only missed most of Voidrunner's 51-a-frame chain under even pace) and per-line registers for the
  picture ($D016 $D018 $D020-$D023 recorded by raster line at each write, each pixel row drawn with its line's):
  Voidrunner's raster IRQ ($0314 -> $5C14) sets $D021 every 3 lines from the table $5C98 (the grey bars, the
  yellow line, the title's rainbow); its last IRQ ($5C45, X = $32) does the frame's work (sound $6C09, joystick
  $5FBA, ...) - ~9,700 cycles a frame, half the CPU.
- Voidrunner C64 variables (our disassembly of logs/vr64/ram3000.bin, tools/dis6502.py): main loop $6350 (JSR $677E
  ships every 64 passes ($677C counts down - passes a frame from it), $68D8 shots every 24, $47B6 enemies every 48,
  $506F colours; $4F02 = the life is over). Ships: 4 formation cells, column $659C + k, row $65A0 + k, state $65A4 + k
  (negative: gone), drawn by $66E6 as character $E0 + state (slot 0 green, the rest red). Shots: column $68CB + k
  ($FF none), row $68CF + k, life $68D3 + k, direction $69FE + k (deltas $68B3 / $68BB: 8 ways). Enemies: 32 slots,
  column $4396 + k (negative: none - stale slots keep coordinates), row $43B6 + k, type $43D6 + k (behaviour routine
  via $44E7 / $44F7), timer $4416 + k. Background: $640F's erase draws the star pattern, character
  $6450[row & 3] + (column & 3), colour 8. Screen $0400, 40 x 24 (status row 24), charset $2000.
- vr64_view (smooth look): ships, shots, enemies glide (trail); read at $6350. The ships are drawn from their own
  variables (the formation's cells are side by side: mid-move a slot's old cell shows the next ship - drawing from the
  screen made a ship jump a cell ahead and back) with every $E0-$E7 character hidden; other things draw their
  screen character, and the same character in an untracked neighbouring cell is hidden (drawn a step ahead mid-pass).
  Pass clock {$6350, 222}: passes are very uneven (median 98 cycles, up to 15,948 - the enemy batch) and the IRQs'
  time is outside the share; the pass log's mean (197) ran play 23% fast, so calibrated on the in-play passes a frame
  (two seeds: even 37.7 vs original 36.3 at 215). Green ship, busy play, run-ahead 0 / 3: moves in 278 of 491
  pictures, <= 8 px a picture, no multi-cell jumps (original: 80 moves, 8-10 px jumps).
- Voidrunner C64 raster chain (2026-11-29, owner: the top pattern "strobing", the bottom one missing). The chain
  ($5C14: at each IRQ $D021 = $5C98[X], next compare = $D012 read + 3; X = 0..$32 from line 50, the last does the
  frame's work) must step 4 lines (an entry is half a character row: the laser's row test is entry / 2): on the
  machine the handler reads $D012 ~65-68 cycles after the IRQ - always the next line. Three faults in c64lite: (1)
  the pass clock topped machine time up at once at a pass's start, so an IRQ due mid-pass waited for the next pass
  (329 cycles a step): the chain plus the frame's work outran the frame and ran every OTHER frame (the strobe). Now
  the pass waits at the loop's top 4 cycles at a time and takes IRQs as they come (pass_wait; an IRQ's RTI back to
  the loop's top isn't a new pass). (2) The raster spread the CPU's cycles evenly over the lines; now each line has
  its cycles, 23 on a bad line (by $D011's scroll). (3) A load reads on its last cycle: $D011 / $D012 reads are 3
  cycles on. After: the chain's entries at 50, 54, 58 ... every frame, bars top and bottom fixed on their lines (line
  195 in every picture). Native vs VICE ($677C, original pace): 38.4 / 35.1 / 33.4 / 33.8 vs 39.1 / 34.8 / 33.3 /
  33.4 passes a frame; GR C64 3.118 vs 3.111 frames a cell; Matrix C64 original idle 105.4 / held 87.1 (unchanged).
- Voidrunner C64 laser ($506F every $C0 passes): a background band = one table entry; entry $505F (0..47) in colour
  $5061[entry & 7] (the "rainbow" is by position), the entry's own value in $506D ($FF: none). Every $506B steps a
  zap at $5060 flashes $5061[$506C & 7] for 7 steps ($506C counts down after the write; its value in $506E) and kills
  a ship on row entry / 2 ($4F02 = 1). vr64_view (smooth): the laser a leading glide track (lane 0..47), drawn at a
  fractional entry - the lines from the frame's $D021 writes (c64lite::BgWriteLines), edges blended by coverage -
  its colour fading from the entry's to the next one's; the zap flashes HARD, the game's colours (owner: faded, it
  read as appearing a second late and killed him - it starts on the laser's own row, so it only shows once the
  laser moves on); the hidden entries in their own colours (c64lite::RenderScreen's BgFn: each line's background, RGB). Measured: original
  steps 4 lines every ~5 frames; smooth moves ~0.4 line a picture (120 Hz), no jumps.
- Voidrunner C64 pass share FOLLOWS the game (c64lite SetPassClock follow; games8 NativePassClock *follow): the mean
  of the last 384 passes' own cycles (a whole number of its 24 / 48 / 64-pass work cycles: no ripple; start 222).
  A fixed share can't fit: a pass's cost follows how much is alive (2-3x over a game) - 222 ran busy play 12-17%
  fast or slow by seed, and runs with different seeds play different games, so passes a frame can't calibrate it.
  Matrix keeps its fixed 188 (owner-approved feel).
- Voidrunner C64 DIRECT ship control (2026-11-29, owner: movement "stiff and too bouncy ... the screen output is
  fighting the input"; asked to take the ship over). Cause: the mover $677E steps the whole formation a cell every 64
  passes (~1.7 frames, uneven) on a free-running count, the stick latched once a frame by the raster IRQ ($5FBA): a
  push's first step came 0-3 frames late at random, the pulse scheme beat against it, the trailing glide + run-ahead
  took steps back. Now (setting ship_control = direct, default; ship_curve 1 = proportional; menu CONTROLS):
  vr64_view's pilot, at each pass ($6350), patches the mover's LDA $5FBA ($6792) to LDA #dirs and keeps the lead's
  position in fractions of a cell, moved by TIME at the game's measured rate (full push = rate / 64 cells a frame,
  rate = passes a frame over the last 256 passes) - by passes it lurched (none run while the frame's IRQ works). When
  it rounds to another cell: $677C = $677D = 1 + that direction - the game's own step (formation, mirrors $6770,
  limits, redraw, hits) that pass. Idle: no direction, the game's count runs (its redraw). A let-go axis settles onto
  its cell at half top speed; a refused step holds the cell while pushed that way; the game moving the ship itself
  (new life / level) snaps. Drawn: the lead at the position (interpolated between passes, past the last one at its
  velocity, clamped 0..39 / 0..23), the others at their cells + the lead's offset (turned by $6770); a piloted ship is
  drawn from the REAL frames (ship_ahead ignored: it answers at once). c64lite: RamW(), and the sync observer is no
  longer called again when an IRQ returns to the loop's top (GR / Matrix C64 pictures byte-identical). Measured: full
  push 63.7 passes a cell (original 63.8), first step on the push's frame (original: next), pictures 2-3 px every
  half frame (was 4/1 then 4/2), stops dead; 6000 busy frames: lives, levels, edges fine, no jams.
  tools/ship_track.py (a colour's box per --picdump picture).
- Skip intros (2026-11-29, owner: "very important"): Voidrunner C64 enhanced, setting skip_intros = on (default; menu
  CONTROLS "Skip intros (A)"). The game is out of its main loop ($6350) ~24 s at a game's start and each level ("ENTER
  <name> LEVEL", the wipe, the field, the flashing, the formation flying in: delay loops, IRQ countdowns $60C2 ...),
  so no patching: fire (RetroPad B = the pad's A) LET GO after >= 10 frames out of play fast-forwards the real machine,
  controls released, until the CPU reaches the main loop (c64lite::SyncCount changes; cap 4000 frames) - the game as
  it would have been, only sooner. Quiet frames (~0.17 ms each), then c64lite::SyncSid() (the registers as last
  written - quiet frames don't feed reSID); ~12 ms of them per display frame (g_skip_ms; headless: all at once). A
  title press starts the game and (until 2026-12-04) its release skipped the intro. Now (owner: "an A press will
  start the loading animations rather than skipping them outright. Then another A press will skip them") a press
  that began on the title only starts the game; the next one skips (retro8 g_at_title: from boot / reset until the
  game plays, and after a GAME OVER - the lives digit at its game-over value out of play; the boot title's digit is
  "5" C64, "0" C16, no use). Checked, both Voidrunners: --press=300:b:15 alone -> the "ENTER YAK LEVEL" intro at
  600; with --press=400:b:15 too -> skip at 415, in play at 600. games8::Skip -> SkipRule {busy $4F02, lives $6534,
  game_over $2F, level_end $45C0}: not while busy (a death's explosion) unless level_end (the level's fly-away +
  next intro skip in one), not GAME OVER, not the respawn after a death (lives below the last play's: the death
  path DECs $6534 at $6390 and replays the arrival, 60-100 frames - first version skipped those, 12 of 15 skips in
  busy play). Measured: title -> play in ~1160 machine frames, ~0.2 s wall (window: ~19 presents); level end ->
  level 2 play (lives +1); sound normal after. retro8 --poke=F:addr:val (native C64, tests: $45C0 = $4F02 = 1 ends
  the level).
## Gridrunner++ (2026-12-01)
- Frogacuda's Gridrunner++ Enhanced Edition 1.2.0 (third_party/grpp, fetched at 5e7a8f98 by get_third_party.sh, branch
  llamasoft-grpp + third_party/patches/grpp; not in our git): tools/build_grpp.bat (called by build.bat) builds it with
  clang + Ninja and OUR SDL (3.4.16; forward-slash paths - SDL's CMake chokes on backslashes) and lays out
  build\grpp\ = grpp_enhanced.exe + SDL3.dll + assets\ + LICENSE.txt / THIRD-PARTY-NOTICES.txt / LICENSES\ (code 0BSD,
  Llamasoft's material reserved). Fresh saves need no setup (splash -> menu); the "setup" is only unzipping his release.
- Our patch: --edition standard|aof opens the FRONT END in that edition (Frontend::startEdition = the menu's switch,
  without its sound; profiles / records / replays kept - his own --aof skips the front end into a bare game), and
  --default-fullscreen (borderless fullscreen until his options.txt exists: his display setting / F11 then rule).
- Launcher: Kind::Program, editions on Up / Down (Game::Edition {id, name, args, art}; ver_grpp = standard / aof),
  each with its cover (Entry::art: art/panels/grpp.png / grpp_aof.png - the view crossfades covers, loaded lazily).
  Started as grpp\grpp_enhanced.exe --edition E --default-fullscreen --save-dir <base>\userdata\grpp (StartProgram
  ours=false: no --from-launcher, which he rejects). Test: copy gridrunner.exe + grpp\ to logs\lt and
  --autostart=grpp/aof (the launcher has no --userdata). His pause menu / controls, not our Back menu or CRT yet.
## Super Gridrunner (2026-12-01) - sgr.exe, src/sgr
- The ST game from Llamasoft on the Atari (C:\LlamatronRecomp, "Gridrunner" there: GRIDRUNR.PRG on the Llamatron disk),
  its Super Gridrunner parts only, copied into src/sgr: machine.cpp (the ST at a high level; the Falcon / VIDEL / DSP /
  blitter / Jaguar pad CUT - machine_falcon.inc gone, frame_bytes_ / cpu_mul_ constants, state version 2), cpu_musashi
  (68000 only), ym2149, disk (MSA / ST; Llamatron's unpacker and STX cut), savestate, log, crash, gridrunner.cpp (its
  docs-disk mode cut; STOCK ST via grid::SetStock), remaster + remaster_grid, rumble (Gridrunner's life-lost pulse
  only). Musashi fetched (third_party/musashi @ 313ebf1b) and built as Llamatron builds it (m68kmake; our m68kconf.h
  in src/sgr/musashi). The strip verified: the same scripted run (tools: --press / --shot, headless) gives
  byte-identical frames at 3000 / 4000 / 5000 before and after; a state saved at 3500 and loaded in a new process
  gives the identical frame 500 later.
- sgr_main.cpp: Llamatron main.cpp's RunGame for this game (pacing: vsync-locked when refresh / 50 Hz is whole, else
  the clock; the remaster's alpha between frames; x8 CPU in play / intro) with OUR Back menu (menu.cpp: GAME - volume,
  restart, save slot / save / load, restart where you died, entry lane, STOCK ST; CONTROLS - controller, ship speed,
  nosecone flick, rumble, Buttons; PICTURE - fullscreen, remaster, run-ahead 0..3, 50 / 25 fps, crt_menu with CRT++
  default and the owner's Llamatron CRT++ tuning for Gridrunner in kDefaults), our crt, settings
  (userdata\sgr_settings.txt), volume (sgr -17.7 LUFS, Llamatron's measurement), pads, runlog. Esc / F1 / Back open
  the menu (Llamatron's Esc = the pause screen's quit: Q still does that). The mouse plays (relative mode; the
  original's controller). Buttons: sgr_pad.cpp maps our controls:: bindings to the "logical" buttons gridrunner.cpp
  reads (a button on its own function = itself, elsewhere = that function's own button, unbound = nothing; Llamatron
  remap.cpp's rule). Saves: userdata\sgr\ (HISCORES.COW over the disk's), states userdata\states\sgr\slot<N>.state.
- Disk: "Llamatron ST.msa" in the repo root (git-ignored *.msa / *.st; from C:\LlamatronRecomp\Private; Jeff Minter
  distributes it). Launcher: Kind::Program "sgr.exe" (ours: --from-launcher), status "game files needed" without an
  ST image; --autostart=sgr. Tests: sgr.exe --headless --userdata=logs\... --frames=N --press=600:mleft:4
  --press=1500:mleft:4 --press=2000:mleft:4 --press=2400:mleft:4 --press=2600:mleft:2000 (play from ~2900)
  --shot=N:f.bmp; --save-state=N / --load-state=N; windowed --window=1280x800 --rshot=<present>:f.bmp, --menu[=all].
## Gridrunner iOS (2026-12-01)
- Minotaur Project Remastered's build, unchanged (owner 2026-11-28: ship the exe with the IPA, include the source):
  C:\Gridios's single-exe Gridrunner.exe (touchHLE MPR fork, MPL-2.0; the 1.2 IPA, every game's options line and the
  bezel built in; window title "touchHLE mpr-1.2-16-gabd25100"). tools/get_grios.sh copies it to build\grios\ and
  checks that describe string; its source = third_party/touchhle (get_third_party.sh: the PUBLIC mirror
  jedeyesniv-art/MinotaurProjectRemastered-touchHLE @ 92fe9f2a = the private fork's abd25100, author email
  rewritten; vendor/ submodules not fetched). Never push to / from C:\Gridios\touchHLE-src (its rules).
- It needs nothing beside it: writes touchHLE_options.txt / OPTIONS_HELP.txt / touchHLE_log.txt / touchHLE_sandbox
  (saves, scores) next to itself - its own saves, not MPR's play folder's. Its options: fullscreen, Back quits.
- Launcher: Kind::Program "grios\Gridrunner.exe", ours = false (touchHLE takes only its own arguments: no
  --from-launcher), no arguments; --autostart=grios (tested: window to the front, files written in grios\).
- Our menu over it (2026-12-01, owner: settings + quit to the launcher from anywhere), hosted by the LAUNCHER, touchHLE
  untouched (Game::host_menu): while it runs, Back on the pad (SDL background pad events, now always on; the
  launcher's own controls still need focus on Windows) or Esc (a global hotkey only while it runs, WM_HOTKEY through
  SDL_SetWindowsMessageHook) captures its window's picture (lwin::CaptureWindow, GDI), freezes the process
  (lwin::SuspendProcess = NtSuspendProcess) and raises the launcher with the game's menu (menu.cpp, its accent) over
  the dimmed picture: Resume (waits for the pad's buttons to be let go, thaws, gives it the front), Restart (applies
  the settings), settings for its next start (launcher_settings grios_volume x master_volume -> --volume,
  grios_bezel plain -> --plain-bars, grios_detail 0 -> --no-enhancements, grios_deadzone -> --deadzone,
  grios_fullscreen 0 -> --windowed: touchHLE applies command-line options after its file), Return to launcher
  (WM_CLOSE to its window = touchHLE's clean quit, "User requested quit" - applicationWillTerminate; terminated after
  5 s). touchHLE's exit button moved Back -> LB (--exit-button=LeftShoulder: the pause screen's Exit / quit on the
  title; LB was unused); B still quits from the title. Tests: gridrunner.exe --autostart=grios --game-menu-at=S
  --shot=f.bmp [LAUNCHER_GAME_MENU_ACTION=resume|restart] - all three checked (resume: the game's CPU time runs on).
- HANG FIXED (owner's first pad test): freezing the game BEFORE taking the front deadlocked the launcher - taking the
  front (SDL_RaiseWindow, ForceForeground's AttachThreadInput / SetFocus) sends the old foreground window, the
  frozen game's, synchronous activation messages that never return (both "Not Responding"; the game's 41 threads
  Suspended; NtResumeProcess on the game freed both). Now: picture, front (waited for, <= 0.5 s), THEN freeze; never
  message or attach to the frozen process (resume first, then SetForegroundWindow). Scripted tests hadn't hit it.
## Gridrunner 2018 - Minotaur Arcade Volume 1 fixes (2026-12-01)
- The owner's two mods (C:\Completed Projects\MinotaurArcade4K; the zip on the Desktop held the same DLLs, byte-identical
  to that project's builds), sources in src/ma (README.txt): d3d11.dll for the DirectX 11 version (every display mode
  listed - the launcher stopped at 2048 x 1536 on a 4K TV -, its launcher skipped, fullscreen) and opengl32.dll for the
  OpenGL beta (the tilemap shaders' texture(..., 0) rewritten to textureLod when NVIDIA refuses them; 60 fps at 120 Hz).
  Built by CMake (enable_language(ASM): stubs.s + the .def forward every export) into build\ma; exports checked equal
  to the originals (51 / 368). Our one change: mod.cpp checks SizeOfImage before reading the game's code at RVA
  0x101E10 (loaded into another program - a test in Python - it crashed it; the original's fault was caught by the
  loader by luck).
- Launcher (the Tempest Collection's Steam-helper way): kSteamHelpers {app, name, folder, dlls, Proton override,
  needle}; start_steam copies the DLLs next to the game (lwin::CopyIfDifferent; Steam's verify / updates leave extra
  DLLs alone) before steam://rungameid; status "helper missing" (A still starts it) without build\ma; under Proton
  "setup needed" with the launch option WINEDLLOVERRIDES="d3d11,opengl32=n,b" %command% when localconfig.vdf's
  LaunchOptions lacks "d3d11" (lwin::SteamLaunchOptions - read only). --autostart=gr2018 with LAUNCHER_DRY_URL=1 copies
  without starting (checked: both DLLs land in steamapps\common\Minotaur Arcade Volume 1). Deck: untested.
- Our menu over it too (2026-12-01, owner: no way to quit it): Game::host_menu for gr2018 - Back on the pad (no Esc
  hotkey: the game's keys are its own; F1 = its fullscreen) freezes it as Gridrunner iOS's; menu = Resume (a game
  minimised by losing the front is restored) / Return to launcher (WM_CLOSE, ended after 5 s). lwin::FindProcess now
  opens with PROCESS_SUSPEND_RESUME | PROCESS_TERMINATE. Owner to test with the real game (Steam).
- MinotaurArcade.exe is ONE program for the game select screen, Gridrunner and Goat Up ("MINOTAUR ARCADE CORE", "GAME
  SELECT SCREEN", "PRESS 'A' FOR GRIDRUNNER / 'B' FOR GOATUP", "PRESS Y FOR GAME SELECT"). No switch picks a game: its
  start-up (0x14009B6D0 in the GL beta) strstr's "-mode" (atoi -> [rsp+0x34], never read) and "-else" (unused), then
  SteamAPI_RestartAppIfNecessary(906110); MAGRID_* / MAGOATUP are leaderboard names. Straight into Gridrunner would be
  the mod (src/ma, in its process) pressing A when the select screen is up - needs the screen found in its memory.
- The launcher logs now (userdata\logs\launcher.log via runlog, not in --autostart / --shot tests): Steam's process
  found, window pushes, the menu's trigger / opening / closing, the game ending.
- Owner's test (log): every Back opened the menu and the next closed it - but the picture: Gridrunner 2018 (GL beta,
  "Start FullScreen") is EXCLUSIVE fullscreen; frozen before it had handled losing the front, its picture stayed over
  ours ("paused, no menu"; then a menu that couldn't be used, or the picture gone - a race). Now the launcher waits for
  its window to minimise (IsIconic, <= 1.5 s, logged) before freezing it; Resume restores it. The menu reads the pad
  Back came from (menu_pad; FirstPad() can be another of the owner's several pads: Xbox, DualSense, virtual ones).
- Second test: "minimised after 0.00 s" every time = the wrong window watched (FindProcessWindow: the first visible
  one; the GL beta has more than one). Now lwin::FindGameWindow (the window in front if it's the game's, else its
  largest visible non-minimised one), remembered for the menu (game_hwnd), logged (class, size). And a relaunch after
  "Return to launcher": the launcher saw a start press - now after a game the pad is ignored until every button is
  let go (+0.3 s). Launcher log lines are timestamped (Note()).
- Mouse pointer over the game (owner): src/ma/hide_cursor.h, in both mods - subclasses the game's window (GLFW30 /
  OVRAppWindow, found by a thread) so WM_SETCURSOR over the picture sets no cursor while the mouse has been still 2 s
  (a move shows it; a 250 ms timer from the window's thread hides it again). Tested on a stand-in GLFW30 window in
  Python: hidden idle, shown just after a move, hidden 2.3 s later.
- Start options and the DualSense (2026-12-05): gr2018_launch.txt (written by the launcher's GRIDRUNNER 2018 section:
  screen mode, fullscreen, Normal / VR) read by src/ma/launch_choice.h in both DLLs. Pads: the game (GL beta) reads them
  through GLFW 3.3 - XInput by its own LoadLibrary / GetProcAddress (so hooking the exe's XINPUT1_4 #2 import did
  nothing), DirectInput for the rest, a DirectInput pad being a gamepad only if GLFW's built-in SDL mapping list (strings
  in .rdata, read by glfwInit) has its GUID "030000004c050000<pid LE>000000000000". It has the DualShock 4, not the
  DualSense. src/ma/dualsense_glfw.h rewrites, in DllMain, two "platform:Mac OS X" PS4 entries in place as Windows
  ones for 0CE6 (DualSense) and 0DF2 (Edge), PS4 layout (= the DualSense's DirectInput one). Owner-tested: works.
- Games from outside Steam (2026-12-05, owner: as the Tempest Collection, "if they got them from a different store"):
  Revolution and Gridrunner 2018. Launcher settings grrev_exe / gr2018_exe = the program of a copy from elsewhere;
  menu "GAMES FROM OUTSIDE STEAM": choose its .exe (SDL_ShowOpenFileDialog, answer via g_pick on the main loop) / use
  Steam's again. Order: a chosen program (missing -> "program not found") > Steam's install > DetectOwnCopy (fixed
  drives' Amazon Games\Library, GOG Games, GOG Galaxy\Games, depth 3, once a session; LAUNCHER_NO_DETECT=1 skips).
  GameFolder(app) is where the helpers, grrev_helper.txt and gr2018_launch.txt go. Started by the launcher itself
  (StartProgram, its folder) and watched as our own games (child: our Back menu as before); under Wine
  WINEDLLOVERRIDES (SteamHelper::wine_dlls) is put in front of Proton's for the child. Detail line drops "STEAM".
  Tested with a fake copy (LAUNCHER_DRY_URL=1: helpers + gr2018_launch.txt copied, "would run"; the panel; a deleted
  program's status). NOT tested: a real copy from another store (its build may differ from Steam's: Revolution's
  helper patches memory, the GR2018 mods check the code they patch), the file dialog by hand, the Deck.
## Gridrunner Revolution (2026-12-01): our menu over it
- steam_exe GridRunnerRev_PC.exe (the launcher now waits for and watches it), host_menu as Gridrunner 2018: Back ->
  Resume / Return to launcher (its accent). A hosted Steam game whose window fills its monitor (lwin::CoversMonitor)
  is waited for to minimise before freezing (not just gr2018). Its input is DirectInput; its readme: "any gamepad
  button will also act as confirm" in its menus - Back may confirm there too (owner to check). Owner to test.
- Revolution helper (2026-12-01, owner: the menu took a second or two - exclusive fullscreen = a TV re-sync - and
  "open up the framerate over 60"): src/grrev/d3d9_proxy.cpp, the Tempest Collection's Space Giraffe helper (same
  Neon engine; Revolution is also 32-bit, SteamStub-wrapped, D3D9) without its dialog answers / DirectInput deadzone:
  CreateDevice / Reset made windowed, WS_POPUP over the monitor, backbuffer = monitor, interval ONE; presents/s logged.
  grrev_helper.txt next to the exe (optional): borderless, vsync (1 / 0 uncapped / -1 game's), max_fps, dpi_aware; log
  grrev_helper.log there. Built 32-bit by tools/build_grrev_helper.bat (vcvars32 + cl, as Tempest's; from build.bat)
  -> build\grrev\d3d9.dll; kSteamHelpers copies it in (Proton: WINEDLLOVERRIDES="d3d9=n,b" %command%). Measured with
  the real game: it asks Reset(windowed 0, rate 60) -> borderless 3840x2160, 120.0 presents/s on the 120 Hz TV; our
  menu opens in 0.08 s (no minimise wait: "exclusive" now = gr2018, or grrev without its helper). Speed at 120: Neon
  moves by the clock (Space Giraffe checked by the owner) - owner to confirm for Revolution.
- Speed (owner): at 120 fps Revolution ran FAST - its game logic steps per frame (unlike Space Giraffe's): the helper
  caps at 60 by default (max_fps 60; vsync on a 120 Hz screen = each frame two refreshes). 120 at the right speed would
  mean patching its timing in memory (the code is SteamStub-encrypted on disk) - not attempted.
- Load time (owner: "preparing graphics" slow): the helper's 5 s log (textures made, render target switches, frame
  work) showed ONE ~7.3 s frame of the game's own work, then the title at ~10 s - the same as the game as it was
  (measured with grrev_helper.txt borderless 0 / vsync -1 / max_fps 0, then the file deleted). A minute-long load seen
  once = a cold start.
- Pad (owner: "any button will press OK in a menu"; wants B = Esc to back out): the helper hooks DirectInput8Create
  (IAT, as the Space Giraffe helper) -> each device's GetDeviceState / SetDataFormat (vtable 9 / 11). For the game's
  joysticks (DIJOYSTATE(2): buttons from byte 48): esc_button (default 1 = B) cleared and an Esc key sent instead
  (SendInput, scan code 1, only while the game is in front); hide_button (default 6 = Back, the launcher's menu)
  cleared. input_log logs every press with its index - DirectInput's numbering of the owner's Bluetooth Xbox pad is to
  be confirmed from that log; settings in grrev_helper.txt (esc_button / hide_button / input_log). Owner tested: A 0,
  B 1 (-> Esc, backs out of menus), Back 6 - the defaults; input_log now off by default.
- AUDIT (2026-12-01, owner: "any effects missing that I'm not picking up on"): its own log (GRpppPCLogFile.txt) all
  OK (ps/vs 3.0, 92 pixel shaders, render targets, XACT on the TV, DirectInput); the helper now logs every failed
  Direct3D call (draws, CreateTexture / RenderTarget / DepthStencil / VB / IB / VS / PS, StretchRect, scenes; device
  lost) - NONE in 2+ minutes of title and play. Found: the music-reactive effects listen to the Windows default
  RECORDING device (DirectSound capture, its readme) = the owner's headset mic: exactly 0.0% for 2 minutes.
  Fixed: loopback = 1 (default) - a WASAPI loopback thread records the default output (48 kHz float -> the game's
  44.1 kHz 16-bit stereo, a 1 s ring) and each Lock of its capture buffer is filled with the latest samples (as Stereo
  Mix gave it in 2010). Measured after: rms 3-27%, peaks to full scale. The readme: "there isn't a lot of
  audioreactivity in this game" - subtle by design (Jukebox Mode shows most). dsound imports by ordinal: HookImport
  takes one (DirectSoundCaptureCreate8 = 12). Build links ole32.
- Our menu over Gridrunner++ too (2026-12-01): host_menu, Back (it never reads the pad's Back: Start / A / B / X /
  d-pad only) -> Resume / Return to launcher, its accent. Patch 0002 (third_party/patches/grpp): --quit-on-close - on
  a window close (our Return) Frontend::close() (the run finished, records flushed) and out, no "Save Replay?" prompt
  (it would sit hidden behind the launcher until the 5 s kill). Tested (scratch folder, --autostart=grpp/standard
  --game-menu-at=8): return 0.13 s after Return; resume runs on. Borderless (--default-fullscreen): no minimise wait.
- Analog rotation (2026-12-04, owner: right stick "wide deadzone, no analog effect from distance of pushes", once
  reversed at the start; the left stick is fine - the engine's curve). Found in the decrypted code (helper setting
  dump_image = 1 writes the image + the pad's callers; 2 = hardware data watchpoints on the input values; capstone):
  the engine's pad read 0x416740 (GetDeviceState from 0x4168e8; ranges -1000..1000, no DirectInput deadzone) gives per
  axis 0 within 200, else (|v| - 200) / 800 with the sign; the profile (G = [0x54d54c]; pad 0 at G+0x155368: move X,
  move Y, rotate X, rotate Y axis indices, Xbox default 0 1 3 4) picks them; 0x442a80 smooths (0.8 a frame in pad
  mode) and hands them on (pad 0 rotate X -> G+0x152074). The rotation code 0x468f90 sets the turn rate [0x89f238]
  (radians a frame, added to the angle at G-block +0x153c by 0x44d6c0, which only wraps it - no speed limit): in pad
  mode ([mode+0x32a4]) |x| <= 0.1 -> 0, else a FIXED 0.1 (dead area ~28% of the travel); out of pad mode the stick's
  sign is the other way round. Helper: 0x469046 -> RotateStub: raw right stick past rotate_deadzone (10%) -> rate
  sign(x) x 0.1 x rotate_speed (110%) x t^rotate_curve (2.0); else the game's own code (keys, mouse buttons). The
  thrust check 0x45975e (|rate| > 0.1) compares with 1e-6. Code bytes checked before patching. Owner tested: the
  pad-mode sign was wrong ("reversed for the whole run") - the out-of-pad-mode sign is right; curve 1.6 "a bit too
  shallow" -> 2.0 "feels good"; top speed +10% (110, to be tried). Settings rotate_analog / rotate_deadzone /
  rotate_curve / rotate_speed in grrev_helper.txt.
- Twin-stick aim (2026-12-04, owner: "rotate to where we point the stick ... 80% quicker"): rotate_mode = aim (the
  default; speed = the above): the ship (esi at the patch; angle +0x153c, -pi..pi) turns toward atan2(x, -y) of the
  raw rotate X / Y (profile +0x155370 / +0x155374) - the thrust moves along (sin a, -cos a): 0 = up, larger =
  clockwise - at up to rotate_aim_speed (198% = 110% x 1.8; 0 = instant), landing exactly; radial deadzone; let go =
  keeps its heading; while held the thrust check's threshold is -1 (a turn even when lined up). Owner: "awesome".
  Flicks (owner: "it will spin out for a moment" on a flick): the stick's spring-back overshoots the centre, past the
  deadzone, and was read as an aim the other way. Now the aim is set only past rotate_aim_threshold (50%); below it
  the last aim is kept, and after letting go the ship finishes its turn (dropped 0.5 s after release); the thrust
  check sees no turn held while it finishes.
- No mouse while a pad is in use (2026-12-04, owner: the cursor moved the level select; mixed with the stick the ship
  jumped to the mouse; the bee pointer showed through the loads). The game reads the mouse only from window messages
  (imports: no GetCursorPos / raw input / DirectInput mouse): PeekMessageA hooked, client mouse messages -> WM_NULL
  while a pad is active (the game created a joystick and its last read succeeded - from creation, before the first
  load). The bee is a Windows cursor (resource 0x90): the class cursor (0x405340) cleared + SetCursor(NULL) on the
  game's thread, its SetCursor calls held back; back when no pad. With every move dropped, the game kept its mouse at
  the centre - over the level grid, which takes the d-pad's place ("a single level ... highlighted"): one
  WM_MOUSEMOVE to (0,0) is posted and let through when a pad comes into use (owner's idea: "hide the mouse in the top
  corner"; real moves are never passed as the corner - the ship follows the mouse in play). pad_blocks_mouse.
- Launcher settings (2026-12-04, owner: a Revolution section in the launcher - name, controls, the sliders): the
  launcher's settings menu (Back) while its panel is chosen and our Back menu over the game: Controls (Pad / Mouse &
  keys), Right stick (Aim / Turn speed / Game's own), Aim turn speed, Aim needs a push of, Top turn speed, Turn curve,
  Right stick dead zone, High-score name. launcher grrev_* -> WriteGrrevSettings: grrev_helper.txt in the game's
  folder (other keys kept), before each start and when a menu closes; the helper re-reads the file when it changes
  (0.5 s poll): applied on resume. The rotation patch is now always installed; rotate_analog 0 runs the game's own
  through it (the thrust check back at 0.1). The menu's Text item (a name: pad letters or typing) ported from the
  Tempest Collection's menu (only that: its key binding / reset-all need newer controls / settings).
- High-score name (2026-12-04, owner: "asks for our name for the scoreboard ... auto-fill and complete"): found with
  memory snapshots (dump_image = 3: F9 saves .data + the engine block, a beep; the owner's run entering JOHN: the
  buffer 0x5a0268 went "" -> "_" -> letters -> JOHN). A score that makes the profile's 8-entry table (0x48d660) opens
  the entry (UI state 0x59c690 = 0x3c); each frame 0x435900 calls the picker widget 0x48dad0 (buffer 0x5a0268;
  argument 18 = 0x5a02e8, "don't send online"; returns 0x1e when confirmed). Its confirm: the name (UTF-8 from its
  wide text) in the buffer, copied 0x40 to the profile's last name ([G+0x15691c]+0x3b06), [0x5a02e8] from its own
  switch, [0xf136ec] = 0; then the game copies it to 0x5a0300 and inserts it (0x48d760). [0x5a02e8] = 0 -> the
  online scoreboard (state 0x12c, "syncronizing", long gone). Ours: 0x435900 -> NameStub: with score_name it does
  the confirm's writes, online flag 1, returns 0x1e (no picker); without, a tail jump to the widget. Installed at
  the game's first PeekMessageA. Upper case, at most 40 (the launcher: 12). Owner: "that was good".
- PlayStation pads (2026-12-04, owner: the DualSense "doesn't work ... without steam input"): DirectInput gives it
  (probe: tools in C:\Tempest2k\tools\dinput_probe.cpp, 32-bit) as "DualSense Wireless Controller", type 00010215;
  the game gives every pad its Xbox profile (logged: buttons 1000 2000 4000 8000 100 200 20 10 for 0..7; axes
  0 1 3 4). The DualSense: right stick lZ / lRz, triggers lRx / lRy (rest -1000 = rotation held), buttons Square 0
  Cross 1 Circle 2 Triangle 3 L1 4 R1 5 L2 6 R2 7 Create 8 Options 9 L3 10 R3 11 (owner's presses). Helper:
  vendor 054C (GetDeviceInfo's product GUID) -> SonyAsXbox on each read, first thing: A Cross, B Circle, X Square,
  Y Triangle, LB / RB L1 / R1, Back Create, Start Options, LS / RS L3 / R3; lRx / lRy the right stick, lZ the
  triggers (L - R), lRz 0. sony_layout. Owner: "really good".
- Crisp sprites (2026-12-05, owner: "a kind of ugly filter on sprites ... have them in their crispy glory as an
  option"): crisp_sprites; launcher "Sprites: Smooth (the game's) / Crisp" (default Smooth). The game binds its
  textures mostly without SetTexture (state blocks: a logged frame had ~875 draws and no SetTexture /
  SetSamplerState), so a first try at SetTexture only made the text crisp. Now at each draw: the texture really bound
  on stages 0 / 1 (GetTexture); one of its own (not D3DUSAGE_RENDERTARGET) is drawn with POINT MIN / MAG, the game's
  values put back after. Its render targets (all 512x512: glow, trails, the screen effects) keep their filtering.
  Owner: text, numbers, arrows and effects crisp. The ship and sheep stay soft: they are not sprites but clusters of
  one soft dot (a 64x64 radial gradient the game makes at run time, D3DUSAGE_DYNAMIC, drawn ~450 times a frame
  through its own pixel shader) - seen on screenshots with crisp on / off (dump_image = 5). A sharper dot was offered
  (an art change); owner: keep Crisp as it is.
  Its picture assets: the sprite sheet 256x128 (sheep, pickups, bullets, splats), the font, the Llamasoft beasts -
  filled through UpdateTexture from system-memory copies (dump_image = 4 saves them); chunk.chunk holds them.
  From our launcher it then failed ("not recognising the dualsense at all"): SDL3's HIDAPI driver switches a
  Bluetooth PlayStation pad to "enhanced reports", which breaks DirectInput for other programs until the pad is
  switched off. SDL_HINT_JOYSTICK_ENHANCED_REPORTS = "auto" in the launcher and retro8 (no rumble there), "0" in
  sgr.exe (its rumble would switch it): no rumble on a Bluetooth PlayStation pad in Super Gridrunner (owner's
  choice); USB and Xbox pads rumble. Owner: "that worked" (after switching the pad off and on).
- Neon (Revolution's light-synth engine) shown alone, 2026-12-05: started here, handed over to the Lightsynth
  Collection as Neon Rev - C:\Lightsynth\neonrev (its own DLL, notes and tools). Nothing of it is in this repo.
## Play folder (2026-12-01)
- PATHS WITH ACCENTS / NON-LATIN LETTERS (2026-12-06, a player's report on 1.0: "retro8.exe not found" on the 8-bit
  panels): SDL gives paths in UTF-8 (SDL_GetBasePath / GetPrefPath), but a char path on Windows (fs::path(const
  char*), fopen, ifstream, LoadLibraryA - ours, Frogacuda's and the cores') is read in the system code page, so
  "Téléchargements" became "TÃ©lÃ©chargements" - nothing found, no art, a stray userdata folder made beside it; GR++
  quit ("Cannot read TGA"). Fix: res\utf8.manifest (activeCodePage UTF-8, Windows 10 1903+) in retro8 / gridrunner /
  sgr (CMake sources: the linker merges it) and merged into grpp_enhanced.exe by tools\build_grpp.bat (mt.exe) -
  process-wide, so the libretro cores' fopen too. Tested: the release unzipped in "Téléchargements\Игры ゲーム": every
  panel, every 8-bit version (native + VICE x64sc / xvic / xplus4 + Atari800), SGR, GR++, the launcher starting
  retro8. Grrev / GR2018 helpers are wide-char already; Gridrunner iOS (touchHLE, Rust) isn't ours. The Tempest and
  Atari collections have the same SDL_GetBasePath pattern.
- OWNER'S PLAY FOLDER: C:\JohnGames\GridrunnerCollection (the owner copies it to the Steam Deck). Made / refreshed by
  powershell -ExecutionPolicy Bypass -File tools\package_collection.ps1 [-SkipBuild] [-Dest <folder>]: build.bat, then
  GridrunnerCollection.exe (= gridrunner.exe), retro8 / sgr, cores\, system\, roms\, grpp\, grios\ (exe only), ma\ +
  grrev\ (the Steam helpers), art\ (art\panels\*.png), game\ (hard links to the repo's images), README.txt (Deck steps,
  the Proton launch options). Its userdata\ is its OWN: set aside and put back on every refresh; only files it lacks
  come from build\userdata (not cache\ / logs\; settings start fullscreen). ~96 MB, never publish. Test from it with
  --userdata=logs\... and Windows paths (Git Bash /c/... reaches retro8 as C:\c\...).
- Deck test 1 (2026-12-01): native games fine. Hosted menus: the iOS menu worked but was UNSEEN (gamescope shows the
  app's most recently MAPPED window and ignores raises - "game window to the front: refused" throughout). Now under
  Wine the launcher unmaps and maps its window when the menu opens (newest = shown) and unmaps it on Resume (the game
  shown again), mapped back when the game ends; an all-black capture (GL under Wine) = no picture. Steam games on the
  Deck run as their own Steam apps: the pad goes to them, never to us - no menu possible (Steam's own: Steam button >
  Exit game). Gridrunner++ didn't start; nothing recorded why: programs that aren't ours now get stdout / stderr in
  userdata\logs\<id>.log (its fatal error is fprintf'd there), and the launcher notes every start and exit code.
- Deck test 2: the iOS menu is seen and works. Gridrunner++: "Could not initialize OpenGL / GLES library" - SDL on
  Windows makes an OpenGL ES 3.0 context through WGL_EXT_create_context_es2_profile, else ANGLE's libEGL.dll; Proton
  has neither. Patch 0003: when the ES window fails, desktop OpenGL 4.3 core (GL_ARB_ES3_compatibility compiles its
  "#version 300 es" shaders; it already used VAOs); --gl-desktop forces it. Checked on Windows: --play --hidden
  --frames 900 --capture, ES ("OpenGL ES 3.2 NVIDIA") vs desktop ("4.3.0 NVIDIA"): the same frame, GL errors none.
- Deck test 3 (owner): Gridrunner++ runs on the Deck (desktop GL fallback). Everything ours works there; the Steam
  games run but have no menu of ours on the Deck (Steam's own Exit game).
- Owner (2026-12-01): Super Gridrunner plays well on the pad (checked). Starting Gridrunner 2018 straight into
  Gridrunner: not wanted - dropped.
- Add to Steam (2026-12-03): the launcher's Y (keyboard S), as the Tempest Collection's (src/steam_shortcut.* copied
  from C:\Tempest2k, comments only changed). Not in Steam: Steam must be closed to add to shortcuts.vdf (it keeps the
  list in memory and writes it on exit) - "press Y again", steam.exe -shutdown (waits up to 40 s), the entry
  ("Gridrunner Collection", icon steam_art\icon_256.png), the art, Steam started again; the
  old file kept as shortcuts.vdf.bak. In Steam already (on the Deck always): Y writes the art again. Hint: "Y  ADD TO
  STEAM" / "Y  STEAM ART" (none without a Steam account or steam_art). Art: tools/steam_art.py -> art\steam\ (not in
  git; the package makes it if missing) -> steam_art\: capsule 600x900, wide 920x430, hero 1920x620 (no text), logo,
  icon = the VIC-20 Gridrunner's ship (owner's pick) (the wide capsule: each game's own ship over its cover, art\ships\ - README there). Title = Gridrunner iOS's title-screen GRIDRUNNER (owner's pick) read back cell for cell from the owner's 4K
  capture (pitch 9.87 x 13.29 px, four colours), COLLECTION built from its letters in red - see the tool's notes.
  Tested on a fake Steam (LAUNCHER_NO_REGISTRY=1, STEAM_COMPAT_CLIENT_INSTALL_PATH=<folder with userdata\1\config>,
  LAUNCHER_STEAM_NOT_RUNNING=1, --steam-button) with a COPY of the owner's shortcuts.vdf: 16 entries -> 17, ours
  last, app id = the grid files' names; a second press finds it and writes the art; the real file untouched.
  Owner (2026-12-03): added for real, works. The exe's icon (a Steam desktop shortcut showed it blank): res/gridrunner.ico
  (steam_art.py; 16-256 px - 64 up glowing over the grid, smaller the ship alone, crisp) via res/gridrunner.rc;
  SDL takes the exe's first icon for the window too (no hint needed).
## Native Voidrunner C16 (2026-12-01, owner: reviews say the C16 one "looks better but runs worse")
- Measured in VICE (busy play, $373B = the ship mover's pass count): the free-running main loop ($3310) gets 1 to 95
  passes a PAL frame (median 57; neighbours 16 / 92), 1 to 67 NTSC - a pass's cost follows its work (enemies every
  48 passes, ships 96, shots 32; the enemy batch up to ~16,000 cycles) and the C16 has little CPU to spare (the TED's
  steals + 51 raster IRQs a frame through the KERNAL's entry). Everything steps by passes: the game lurches.
- c16lite (src/native/c16lite): a C16 (16K mirrored; SetRam64K = Plus/4) with the real ROMs (VICE's kernal-318004-05
  PAL / 318005-05 NTSC, basic-318006-01 -> build/roms/c16, ship it), $FF3E/$FF3F banking, the TED: timers (single
  clock, 1 reloads, 2/3 run on), raster IRQ (passes the compare, as c64lite), keyboard latch $FD30 + $FF08 (joystick 1
  fire bit 6), 128-colour text (reverse / 256 chars, multicolour), per-line $FF15-$FF19 / $FF07, sound = VICE's
  ted-sound.c (GPL-2) x0.414 (VICE's level: peak 8270 vs 8271, RMS within 4%). Timing: 114 double-clock cycles a
  line (PAL 312 lines, NTSC 262); the CPU gets 65 on the screen's fetch lines (0..$CB), 109 elsewhere, 40 less on DMA
  lines - VICE's rule: attributes (line & 7) == yscroll, codes the line after (a first guess, the line BEFORE, made
  Voidrunner's 4-line bands 6 / 2). Palettes measured off VICE (a colour-test .prg). Boot: BASIC's IMAIN ($0302)
  reached -> program in, RUN in the keyboard buffer ($0527 / $EF); warped until the game's code runs.
- Checked: idle game passes a frame PAL 58.48 vs VICE 58.51, NTSC 39.76 vs 39.12 (+1.6%) - FIXED 2026-12-03, below;
  pictures match VICE's;
  save states exact (load at F + 1 of a save at F - the headless save is after the frame), with smooth look, direct
  control and run-ahead 3 too.
- retro8: emu::Ops (pass clock, free routine, sync count, sound sync, RAM writes, pass log) per machine in Native.
- voidrunner_c16_native ("Voidrunner (C16, enhanced)", first in the launcher's list) - the C64 treatment:
  vr16_view = vr64_view at the C16 addresses (mwenge's labels are addresses): ships col $3558 / row $355C / state
  $3560 (+k), colours $382E + k, turned by $372F + k; mover every $60 passes ($373B/$373C), joystick read LDA $2F81 at
  $3751 (the pilot's patch); shots $388A / $388E (+k, $FF none); enemies $13A2 / $13C2 (32); background char
  $3411[row & 3] + (col & 3) colour $08; laser entry $2086, zap $2087, colours $2088, flash $2093, saved $2094 /
  $2095, raster table $2C65 (rotated once a frame by the chain's last IRQ: the bands drawn from the VALUES written,
  c16lite BgWriteLines). Pass clock {$3310, 205, follow} (pass log: mean 209 PAL / 199 NTSC, median 98): passes a
  frame in play p1 6 -> 40 (PAL), 3 -> 21 (NTSC); neighbours 69, 72, 77, 77 ... (original 16 / 92); the slow drift
  with the game's load kept (as the C64's). Skip rule {busy $1F29, lives $34EE, $2F, level end $15CC}. Direct
  control: full push = the original's top speed (col 20 -> 39 by the same frame), first step a frame sooner. Smooth
  look: lead ship 2-3 px a picture (120 Hz picdump) vs 8 px jumps.
- Ships inverted (2026-12-02, owner: "a box with the arrow shape cut out"). c16lite reversed codes $80+ in hi-res
  characters whenever $FF07 bit 7 was clear - but in multicolour text mode the TED never reverses (VICE ted-draw.c
  _draw_mc_text: the code's top bit is just dropped, hi-res characters too); the game sets multicolour ($2D0B: $FF07
  |= $10), its ships are $E0+. Fixed in GlyphBits (both looks); DrawGlyph now decodes with the line's own registers
  (RowRegs), as RenderInto. Checked against VICE's picture: arrows.
- Bounce on stopping (2026-12-02, owner: "bouncy on the stop"). Two causes in the pilot: a let-go axis settled to the
  NEAREST cell (let go at 20.4 = pulled back up to half a cell), and each pass moved by the stick read NOW while the
  pictures since the last pass had been drawn on at the old velocity (ease off / let go = a step back). Now each axis
  keeps its motion (Pilot::Axis: moving at share v, or settling onto cell t): a pass applies the motion drawn since
  the last one, then the stick steers from there; let go = on at the same speed (at least half) to the cell it is
  moving into, and stop there. Measured (120 Hz picdump, 12 pushes / releases, tools in the scratchpad: lead ship
  D0FFFD's box): 7 backward steps -> 0; 6000 busy frames: all 40 columns / 24 rows reached, lives / deaths fine.
  Voidrunner C64's pilot (vr64_view, the same code) changed the same way: 5 backward steps -> 0 on the same script
  (lead 588D43); 6000 busy frames fine.
- Float / drift (2026-12-02, owner: ships "drifted up without controlling them", "float and bounce quite often", the
  C64 "a lot sharper"). Nothing else in the C16 game moves the ships (its other joystick reads: title, hi-score name,
  game over); our pilot did, three ways - vr16_view only (the C64's left as approved): (1) let go = finish the cell at
  half speed or more: the C16's top speed is about half the C64's (0.35 cells a frame vs 0.63 - the original's,
  checked), so a light touch then drifted on up to ~5 frames by itself; now at top speed (<= 3 frames, about the
  C64's). (2) Off-axis creep: the stick's direction is square-mapped, so a sideways push a little high (1, -0.2)
  moved the ships up at 20% - rows over a long sweep; now a push within kOffAxis (0.3 of the larger share, ~17 deg)
  of an axis is along it, eased in to the full diagonal. (3) After a death (the loop stops ~4 s, the ship respawns in
  place) the pass after the gap moved nothing while PilotAt had drawn a frame on: a ~1/3-cell step back; now the
  move goes on for up to a frame of a gap (move_dt; the rate still leaves gaps out). Measured (pilot log per pass +
  per drawn ship, 120 Hz): scripted pushes - reversals 14 -> 6 (the script's own), the off-axis sweep stays on its
  row; 6000 frames of random analog play: reversals the stick didn't ask for 12 -> 5 (2 at a common game event,
  2 tiny, 1 below), all 24 rows / columns 0..29, no rest off the grid in play. Left: the first picture or two of a
  new life is drawn unpiloted (the glide, then the pilot 0.76 cell back) - the old code too, once in 6000 frames.
- Voidrunner C64 sideways wiggles (2026-12-03, owner: "the stick continue to push after letting go ... tiny
  adjustments on the stick ... translated into a full cell back and to the side ... it feels like I move, then the
  ship does little wiggles after"; the C16 "feels great"). A real pad's stick springs back over 1-4 frames through
  small, often more diagonal readings (owner's GR C64 input log: 1.0 -> 0.47 -> 0.24 -> 0.07, a little off level);
  the minor axis crept a sliver past its cell and let go finished that whole cell. Scripted pushes (clean on / off)
  never showed it - only the owner's own session did. vr64_view now has the C16's three fixes (Ease / kOffAxis,
  let go at top speed, move_dt over a gap) plus: let go under kSliver (0.2 cell, < 2 px) past the cell it left =
  back onto it, not a cell on (also a let go just after crossing into a cell). games8 PlayerPos now has both
  Voidrunners (the input log's cell: slot 0's column / row). Measured on the owner's 87 s session (logs\vrlive,
  --replay; cell moves on an axis the stick never pushed at >= 0.35 of the other in the 8 frames before): 76 -> 1.
- Then (owner: "much better ... still some drifting ... complete, perfect control"): the rest was the stick's spring
  back itself - 1-5 frames reading 0.7, 0.5, 0.3 on its way home, obeyed as a gentler push (median 0.9 cell, up to
  2). retro8 CatchRelease (C64 Voidrunner only; per game frame in ReadPad, so replays match; LivePilot follows it):
  a stick falling >= kDrop 0.2 in a frame from >= 0.4 = let go at once, until it rises kRise 0.05 over its lowest
  or is held steady (< 0.03 change) 2 frames. Travel from the stick's first fall to rest, the owner's session
  replayed: median 1.11 -> 0.65 cells, moving 3 -> 2 frames; from the frame it's caught the ship settles within a
  frame (<= ~0.4 cell: the grid - it must rest on a cell, where its shots start). Cost: a deliberate slow-down (1.0
  -> 0.5 held) pauses ~1.5 frames before going on at half speed. Taps: 0.45 / -0.4 / -0.36 for 2 frames = a cell.
  6000 busy frames: all 40 columns / 24 rows. The C16 has neither (owner happy with it) - offer if the C64 wins.
- Then (owner: left / right "exactly right", but up / down: "the ship continued down by itself", a small nudge down
  went 2-3x further). The owner's 37 s session (logs\vrlive2): the stick sat at a light DOWN reading (0.15-0.45, x
  under 0.1) 190 frames, against 24 up / 14 left / 9 right - a resting thumb, and the stick settling back slowly
  after a push down (0.40 .37 .35 .31 .28 .26 .23 ...), just past stick_inner 0.24: the ship crept down, then
  finished the row at top speed when the reading dipped under. Now setting ship_deadzone (C64 only, default 0.35 =
  the other games' stick_deadzone; menu ENHANCED "Ship dead zone"); the C16 keeps stick_inner. Replayed: vertical
  moves from light / resting readings only (stick never past 0.5 in the 10 frames before) 5 -> 2 (both 0.47-0.48
  pushes: nudges). Nudges 0.45 / 0.55 / 0.5 down / -0.6 up for 2 frames = one cell; 0.3 down held 20 frames: still.
  Open: a steady +0.52 held 32 frames (f1764) still moves the ship - deliberate or a thumb? ask if it recurs.
- Voidrunner C64 enemies and background (2026-12-03, owner: the background "appears low framerate"; enemies "stiff,
  sometimes they flash, sometimes they appear to jerk or stutter"). Four changes, measured headless:
  (1) Pace: every 288 passes in a full field an enemy batch pass runs ~16,000-25,000 cycles; c64lite's kPassOut
  (16,000) took it for "out of the main loop" and ran the rest at real time (~0.6 frame) - the 144 passes between
  two enemy steps took 2.9 / 3.7 frames alternately, and even pace ran the field ~12% fast. Following (Voidrunner
  C64 only) the cut-off is now 60,000 and the pass exit ($6361, games8 NativePassClock exit -> c64lite::SetPassExit:
  the loop's way out to a death / level end) ends a pass at once. Common enemy: a step every 4.14 frames (original
  pace 4.15, before 3.70); GR / Matrix C64 pictures byte-identical, Voidrunner Enhanced off byte-identical.
  (2) Glides: enemy steps are exact in passes (144 for types 2 / 8, 96 for 13 / 14 / 3), but the glide's guess
  started at 1.3 frames and a 4-frame gap was over its 2.5x limit, never learned: glides of 1.3 frames then ~3
  frames still (gap - glide median +2.85). vr64_view EnemyStep: passes a step by type x frames a pass (mean over
  ~384 passes) x 1.06 (glide::Observe known_step); gap - glide now -0.17 .. +0.23 frames.
  (3) Drawing: real one-frame vanishings were rare (~15 in 2,100 pictures: a hit erases the enemy a frame before our
  gliding shot gets there; most "hidden" slots are parked ones never on screen, or two enemies in one cell). Each
  enemy keeps its last-seen glyph (Look) and is drawn from it up to 2 frames while its cell doesn't show it; never
  seen = never drawn.
  (4) Dots: the star pattern is a 32 x 32 px tile (characters $0F-$1E) the frame IRQ ($5C81 -> $4021, effect by
  $47D6 & 7: $404A levels 0 / 3 / 5, $4201 1 / 7 (+ mirrored $42B8 4), $4263 2 (+ mirrored $42AC 6)) clears and
  plots up to 16 dots into ($4311: 16 x 16 grid, multicolour value 1 = $D022, 2 x 2 px) - stepped once a frame at
  most, $4201 every other frame. vr64_view reads the dots back when the tile changes (only if it holds nothing but
  dots), matches each to its last place (<= 1 cell, wrapping, unwrapped coordinates), glides them (glide tracks,
  unit 2 px); the tile's cells drawn with an empty character, the dots drawn in a 4x picture (SetFine(4), as Matrix
  C16; tests --set=test_fine=4) - and every glyph now at quarter pixels (c64lite::DrawGlyphFine). Measured at 4
  pictures a frame: dots move 0-2 fine px a picture (level 1), 1 (level 2, every other frame), 0-2 ($4263: 5 pops in
  ~2,800 - dots meeting). Left to see with a pad: run-ahead's corrections on enemies; enemies in a chain stepping a
  batch apart look bunched mid-glide (true to the timing).
- Voidrunner C16, the same four (2026-12-03, owner after the C64's: "much smoother ... do the same for the C16"). The
  shared parts moved to src/native/vr_smooth.h (cadence, look, dots; Voidrunner C64 pictures byte-identical after the
  move). The C16 had the same faults: an enemy batch pass over 16,000 cycles every 288 passes (215 in 6000 frames)
  and glides of 0.8 frame then 2.5-4 frames still. c16lite: kPassOutFollow 60,000 + SetPassExit, exit $3321 (after
  playerIsAlive's BEQ); DrawGlyphFine, RowReg. Enemy types $13E2 + k: 144 / 96 passes as the C64. Steps (NTSC,
  frames): type 2 / 8 / 14 4.83 / 4.92 / 3.20 vs original pace 4.84 / 4.92 / 3.21 (before: type 8 3.83, ~28% fast);
  gap - glide -0.55 .. -0.03 (no stops). Dots: tile $3C78 (set $3C00), colour $FF16, ONE line tall from the first
  level on (UpdateDynamicCharset writes the second line only while a2CFE = 0; a2CFE is INCed at each level start)
  - vr_smooth's TileDots reads the height; the filled tile with cut-out dots (a12D7 = $FF, title / hi-score
  screens) isn't dots: the game's tile drawn. Measured at 4 pictures a frame: 0-2 fine px a picture (levels 1, 2).
  Matrix C16 (fixed share) and Voidrunner C16 Enhanced off: pictures byte-identical.
- Voidrunner enemies at a steady speed (2026-12-04, owner: the enemies "sometimes slow down and speed up"). Measured
  with retro8 --enemylog=<csv> (vr64_view: each picture's enemies as drawn, with the glide, the run-ahead offset and
  the pass count) + --picdump=650:4600:2:nul, busy_input 650 4600 11; scratchpad enspeed / ensteps / enlocal.py.
  (1) A RUN-AHEAD BUG: c64lite / c16lite (and atarilite) didn't keep the pass count (SyncCount) in Snapshot /
  Restore, so every prediction's passes were counted into the real frames': EnemyStep's passes a step came out
  ~588 for 144, glides ~16 frames for a ~4-frame step (gap - glide median -12), each prediction different - with
  no input at all 87% of pictures carried a correction offset > 0.5 px. Speed per picture vs nominal, middle 80%:
  0.44-2.11 at run-ahead 3 vs 0.79-1.25 at 0. Fixed (the count in the snapshots): run-ahead 3 = run-ahead 0, no
  offsets without input. (2) The steps' own pace: type 8 3.4-5.05 frames a step (middle 80%) in busy play -
  144 passes each (picture-sampled 123-164), the passes a frame 27-43 with the load (the original slows when busy
  too); a gap is within +-6% of its 5-step average, so mostly a slow drift. $4416 + k is NOT a step countdown for
  type 8 (stays 237). (3) Now vrsmooth::SteadyAt: the step's phase exact in passes (passes since the enemy's step /
  its own last step's passes, else its type's; the pass count at a picture from Cadence::sync + the frames a pass
  takes), the drawn place moving at the step's speed and steered 35% of the gap a frame toward the phase's place
  (up to 0.15 cell past it when a step is late; later: back to the cell). Display state, not in the snapshots;
  glide::PosAt when not stepping steadily. Speed / its local mean (+-4 pictures), run-ahead 3: 2-98% 0.95-1.08,
  10-90% 0.98-1.02, stalls 0.4% (the glides after the fix: 0.48-1.21, 0.96-1.09, 1.6%). Voidrunner C16 shares it.
- Voidrunner C16 background dots speed (setting dots_speed, default 0.3; owner: "really fast ... slow them down by
  70%"). The play IRQ steps the dots once a frame (JSR $1028 at $31A9). Skipping the JSR on some frames changed
  the game (the IRQ shorter: more main-loop time). So the call always runs, and on the frames that skip a step,
  c16lite (SetUndoCall) keeps its RAM when the CPU reaches $31A9 and puts it back at $31AC: $FA, $1015-$12D7 (not
  $1171, GetRandomValue's pointer, shared with the sound), the tile $3C78-$3CF7. The frame is picked from the
  machine's frame count (the same in run-ahead's replays); the undo state is in the run-ahead snapshot. Enemy
  steps identical at 1.0 / 0.3; with no input 1 frame of 6000 differs (a pass's phase - the routine's own time
  depends on its state). Dots at 4x: one fine px at a time. vr_smooth's dot step EMA now takes gaps up to 12.
- Voidrunner C16 laser drawn twice (owner: "two lines ... should only be one solid line that splits off when it
  fires"): the raster chain shows colorSequence entry e ($2C65 + e) in write slot e - 1 (entry 0 not shown), and
  the writes lag the RAM's step by up to a frame. vr16_view hid slot e (a black line) and drew the glide an entry
  low, so the game's band stayed beside it. Now slot e - 1 is hidden (and the previous entry's slot on a lagging
  frame, its colour from the RAM table), the glide and the zap drawn at e - 1. Checked by line colours frame by
  frame against look=original: one line, the zap where the game flashes it.

## Native Matrix C16 (2026-12-02, owner: Jeff called the C16 Matrix the best version in an old newsletter)
- matrix_c16_native ("Matrix (C16 / Plus/4, enhanced)"): matrix-c16.zip's matrix.prg (Aaron Liddiment's 1986
  conversion, the 1988 "CST" crack header) on c16lite as a Plus/4 (SetRam64K - retro8 picks it for C16 + matrix),
  joystick port 1, PAL only (as matrix_c16). Launcher: C16 natives rank with the VIC-20's (VIC-20 / C16, then C64).
- Start: SYS 4136 -> $1028: SEI, STA $FF3F (all RAM), copies the program a page at a time from the end-of-load
  pointer $9D / $9E down to under $FD00, then JMP $0100 - a depacker that writes the game back to $1000 up and runs it
  ($01B7, ROMs on). c16lite now sets $9D / $9E with BASIC's pointers when it puts the program in (a LOAD's end).
  The depacker skips bytes with the undocumented 3-byte NOPs $3C / $FC: m6502 now runs all the undocumented NOPs (1,
  2 and 3 bytes; operand fetched, no read). Klaus Dormann's functional test still passes. c16lite reports a jam
  ("CPU jammed at $xxxx (opcode)") and a program that never starts.
- No disassembly exists: our own, by matching its routines to mwenge's C64 one (retro8 --pcprof=F0:F1:<csv>, new -
  native C16: cycles by instruction address, main / IRQ; logs/mx16/findloop.py and tables.py). Main loop $135D: the
  C64's 7 JSRs in its order (joystick $1408, bullet $1560, zappers $15E8, camels + laser zaps $16B9, droid squads
  $1954, deflexor $2105, cheat keys $152A) + $1378, a colour cycle. Variables (C64 label -> C16): previousShipX/Y
  $16 / $17; joystickInput $2D; frameControlCounter $2E (DEC once a pass from $C0: a ship step every 192 passes, the
  half-cell drawn until $60); bulletType $0D, bulletX/Y $30 / $32 (bulletFrameCounter $33, every $0D passes);
  bottomZapperXPos $22, leftZapperYPos $21, zapperSwitch $19, zapperFrameCounter $23; currentLaserInterval $34,
  oldBottomZapperXPos $35, oldLeftZapperYPos $36, oldLeftLazerXPos $37, laserChar $38; currentDroidsLeft $1C,
  droidSquadsX/Y/State $3700 / $3780 / $3800; currentCameloidsLeft $1D, cameloidsX/Y/Color $3880 / $3900 / $3980;
  bombs previousLasersLo/Hi $0380 / $03B0 (k 1..$20); snitchStateControl $1E; bonusBits $2C. Write-a-character:
  $1079 (X $62, Y $61, char $63, colour $64). Screen codes $0C00, colours $0800 (TED: luminance x 16 + hue).
  Characters as the C64's; colours: grid $22, ship $35, zappers $33, cameloids $37, bullet $7F, laser head $51.
  The C16's grid is 2 rows taller: rows 3..23, the bottom zapper on row 24 (left zapper 3..23, the vertical laser
  23 -> 3); the ship's rows 7..23 (columns 1..38). Droid squads enter at columns 10 / 12 (C64: 26 / 28); the random
  numbers come from the raster ($FF1D, the C64's $D012).
- Speed = VICE: idle in play, $2E's count gives 55.5 passes a frame vs VICE 55.1 (+0.8%) - with the DMA line's
  steal fixed (2026-12-03, "C16 timing" below) ~1% fewer: ~54.9 (both paces move together: even / original
  61.60 / 64.09 vs 62.23 / 64.78 before, the same ratio).
- mx_view: the addresses, the grid's last row and the colours moved into its Config (Addrs: kMwenge for VIC-20 / C64,
  kC16Addrs); mx16view::Install. VIC-20 / C64 smooth pictures byte-identical before / after (picdumps of busy play,
  the old build checked rebuilt). Fixed on the way: with ship run-ahead every ship character on the screen was hidden
  - now only in the grid (the C16's status line shows the lives with the ship's character).
- Rules: free routine $16FF (the vertical beam's redraw, the C64's b86DF, 21 rows); pass clock {$135D, 297} (10,600
  busy frames, two seeds: 297.4 / 297.7 mean, median 269, the laser redraw free - stable, so fixed); even pace keeps
  the original's mean (69.8 vs 69.9, 69.5 vs 69.3 passes a frame in play), spread 2.5-3.0 vs 5.1-5.8; PlayerPos $16 /
  $17 (grid stick); FillBox 320 x 200 (all 25 rows).
- Steps, not glides (2026-12-02, owner after a pad test: "the shots appear to come from next to the ship as we're
  moving", "the smoothing on the enemies make them appear to dodge shots", wants the "steppiness" of the other
  Gridrunner games). Cause: the C16 game is fast - a shot moves ~20 px a frame (C64 ~7), the ship a cell every 2.7
  frames - and the owner's settings (ship_motion smooth, ship_ahead 0, run_ahead 3) drew the ship 3 frames behind
  the shots; trailing droids sat up to a step behind the cell the game hits. Measured (moving + firing, 120 Hz
  picdump): shot x - ship x up to 19 px (over 2 cells). Now mx_view Config::steps (C16 only): only the zappers
  glide (leading, as before); the ship, shots, droids, cameloids, bombs and the laser head are the game's own
  characters from the one picture (run-ahead's), its steps and half steps - shot x - ship x 0 / +-4 px, the same as
  look = original; ship_motion / ship_ahead have no effect here. C64 pictures unchanged. Run-ahead's cost: ship
  jumps > 8 px (mispredicted steps shown, then taken back) in 800 busy frames: 19 at run_ahead 3, 1 at 1, 0 at 0.
- Own run-ahead (2026-12-02, owner tried 0 / 1 / 3: "run-ahead 1 feels best", the ship "pings back a cell" at 3 and
  a shot seemed to kill a droid beside it - mispredicted droid places: their randomness is the raster, which input
  timing changes). games8::OwnRunAhead: matrix_c16_native reads run_ahead_matrix_c16 (default 1) instead of the
  shared run_ahead; the menu's "Run-ahead (frames)" edits that key while it plays, and "Run-ahead for the ship" isn't
  offered (its ship is drawn as the game draws it). Checked: shared run_ahead 3, own key unset -> 1 jump > 8 px in
  800 busy frames (as run-ahead 1); own key 3 -> 19 (as before). The owner's NVIDIA overlay "30% CPU" is the system's:
  retro8 measured ~1% of the whole CPU in play (18% of one core with the owner's settings; Matrix C64 14%).
- Name entry (2026-12-02, owner: "even a tiny stick or dpad push takes us two letters over ... Up and down is too
  sensitive"). The grid stick holds a step until the ship's cell changes, up to 8 frames - on the name entry the ship
  never moves, so every push was held 8 frames; the game's loop ($2D2C, "TIME" at $0E6F) reads the stick many times
  a frame and acts on a 1-frame press (right ~6 frames a move, up / down 8 frames a letter, scrolled): 2 moves.
  games8::TapScreen + retro8 Tapper: there, a push / d-pad press = one 1-frame tap along its main axis; held: again
  after 20 frames, then every 10. Checked: flick, d-pad, diagonal = one move / letter; play pictures identical.
  (A high score to test with: --poke=2000:0C05:57 - the score's digits are on screen at $0C04..$0C0A.)
- Checked: light flicks = one cell (diagonal too), hard push 2.7 frames a cell and stops at the edges, d-pad taps a
  cell; smooth ship 1-2 px a picture (120 Hz picdump), no jumps; save states exact (load at F + 1); 20,000 random
  frames: no jams, ship over every column and row, play through deaths and restarts. Not seen yet: cameloid levels
  (random play doesn't get there).
- The scrolling grid (2026-12-03, owner: "play is now excellent ... the scrolling grid in the background doesn't
  appear to scroll smoothly"). The C16 conversion's own effect (the C64 grid only animates at a level's start): the
  zapper routine $15E8, on every other zapper half step ($2E == $24, $23 from 2), calls $231D - the grid character
  $3C00 rotated a pixel down (and with $3E bit 7 each byte rotated left too: diagonal, $239B). By the pass clock:
  a step every 5 or 6 frames (~5.5), held when the left zapper wraps and while the ship is lost. mx_view
  (Config::grid_char, C16 only) watches the steps at the main loop (their time, the period averaged) and draws each
  grid cell's pixels mixed between this step's pattern and the next's by the fraction of the step gone (before the
  frame's step: back toward the last) - a 1 px shift mixed linearly = the pattern moved that fraction. Its state is
  in the view's snapshot (run-ahead). Measured (4 pictures a frame, 1000 frames of play): the bar's centre moves
  0.040-0.057 px a picture (5%-95%), was 1 px every 5-6 frames.
  Drawn finer (owner: a value mix "flickering"; mixed in light - the CRT's v^2 curve, the light within 1% - "90%
  right with CRT on, but very wrong with it off"): the picture is made 4x finer (mxview::SetFine(4) from retro8's
  present; lr::Frame::scale = 4) and the grid cells drawn again with the pattern moved in quarter pixels - only the
  grid's red and black (checked: a quarter pixel every ~1.25 frames). The same picture whatever the CRT setting
  (owner: "the off setting is perfect"); the CRT takes it as a supersampled picture (src = the machine's size), as
  the ST remaster's. retro8's fill box and "sharp" scaling work in machine pixels (box x scale). The mix is gone.
  Headless pictures stay at the machine's size (the grid's own steps); --set=test_fine=4 for the finer one. The "Enter zone" screen's grid (a pixel every frame,
  outside the main loop) is left as it is.
  Still not smooth (2026-12-04, owner: "the loading screen scroll is perfectly smooth, but then the playfield scroll
  is not. I don't buy it's the CRT filter"). Measured (--picdump 2 pictures a frame, test_fine=4, the grid lines'
  phase per picture - scratchpad gridphase.py): it moved on only 40% of pictures, 0.25 px at a time, on an uneven
  2-3 picture cadence - the quarter pixels at ~0.2 px a frame. And the steps (--trace of $3C00: 338 x 5 frames,
  46 x 6 in 2000) made the "share of the step gone" stand still for ~0.9 frame before each 6 (capped at 1). The
  Enter zone grid: a whole pixel every frame - even by nature. Now: GridShown - the drawn place moves on at
  1 / period a frame, steered 10% of the gap a frame toward count + share (share capped at 1.25), never backward
  (not in the snapshot: it only follows); FineGrid draws the pattern at that exact place, a fine pixel crossed by an
  edge mixed by coverage in light (2.2; a 65-step table per colour pair) - only an edge's fine pixel, not the
  whole-pixel fade the owner disliked. Measured: 0.094-0.103 px every picture (2%-98%), no stalls; ~1 ms a picture.

## Native Gridrunner Atari 8-bit (2026-12-02, owner: "an interesting version")
- gridrunner_a8_native ("Gridrunner (Atari 8-bit, enhanced)"): gridrunner-atari8.zip's "Grid Runner.atr" on
  atarilite (src/native/atarilite.{h,cpp}), joystick 1; NTSC default, PAL works (49.86 fps). Launcher: ranks with the
  C64 natives (after them, table order).
- The disk: 3 boot sectors (a loader at $0700, init $0714) + mwenge's gridrunner.xex verbatim from byte 384 (segments
  $2FE7-$40EC, RUNAD $3200); LaunchGame makes itself DOSINI. Display list at $1400: 3 x $70, $42 LMS $1000 (mode 2:
  the status row), 21 x mode 4, JVB; screen $1000 (40 a row: row 0 status, the grid rows 2..20, the bottom zapper's
  row 21, the left zapper's column 0); CHBAS $30; colours via the OS shadows; the deferred VBI at $3F00 (SETBV);
  STICK0 / STRIG0 / CH (any key pauses); POKEY channels 1-4 (AUDCTL 1 = 15 kHz in play). No players / missiles, no
  DLIs. The game cycles COLOR1's luminance ($A0..$AF) a frame at a time: the status text fades in and out - its own.
- atarilite: an 800XL (64K, PORTB banking, the self-test ROM at $5000), the OS = AltirraOS XL 3.11 compiled in from
  third_party/atari800 (roms/altirraos_xl.c, Avery Lee, permissive: keep its notice - release to-do), shim
  src/native/a8os/atari.h. The disk: SIO answered at AltirraOS's $E7F7 (SIOV $E459 jumps there; its own callers use
  $E459) from the .atr - read sector / status, Y = DSTATS, as an RTS. Boot unseen and silent (Option held for the
  first 120 frames, as atari800's "BASIC disabled"; ~31 frames to the game's code). ANTIC per scan line: the display
  list (blank, JMP / JVB, LMS; modes 2-7 drawn, map modes blank), DMA = 9 refresh + 1 instruction (+2 LMS / jump) +
  the mode's bytes on its first line (character modes: 8 fewer - atari800's refresh overlap) + the character data each
  line (modes 2-5); VBI NMI at line 248, DLIs, WSYNC, VCOUNT. GTIA: colours (atari800's NTSC palette formula at its
  standard preset - the emulated version's picture differs only by its RGB565 rounding), TRIG0, CONSOL (F2-F4), PAL.
  POKEY: 1.79 MHz cycle-stepped at the frame's end (64 / 15 kHz, fast clocks, 16-bit joins, high-pass, poly 4 / 5 /
  9 / 17), AC coupled; RANDOM from the poly17 by machine cycle; keyboard code + IRQ. PIA: PORTA sticks, PORTB.
- Checked against the emulated version (atari800 core, same disk, same presses): title picture identical (palette up
  to RGB565); main-loop passes per frame at the start of play identical frame for frame (traced $85, the 32-pass
  counter); sound pitch the same (126 / 30 Hz), level x1.2 of ours raised to match.
- gra8_view (as gr64_view): ship $81 / $82 (char 3), bullet $87 / $88 while $86 = $FF (chars 9 / $0A), left zapper
  row $8B (char 2), bottom zapper column $8A (char 4, row 21), laser head $90 / $8F while $91 = $FF (chars 5 / 6),
  droids $0801.. / $0901.. up to $9B (chars $1F / $3B / $3C), falling pods' screen pointers $0681.. / $06C1.. (char
  $0B; Hi 0 = none); grid char 1, space 0. Observer at MainGameLoop $3543. Steps: ship 144 passes, zappers 288,
  droids 160, laser head 32, bullet / pods 64. The view draws the screen from memory at the frame's end (as its
  tracks); the machine's own picture uses the bytes ANTIC fetched (with run-ahead the zapper showed twice otherwise).
- Rules: pass clock {$3543, 370} (6000 busy frames, two seeds, NTSC and PAL: mean 369-370, median 339 - stable, fixed;
  UpdatePods' screen scan makes some passes ~3,000); no free routine; PlayerPos $81 / $82 (grid stick); FillBox
  320 x 176 at 8, 24 (as the emulated). No intro skip (as the other Gridrunners).
- Checked: save states exact (load at F + 1); full push = a cell every ~2.8 frames; zapper glide 1-2 px a frame
  with run-ahead 3. Not yet: the owner's pad test.
- Owner (2026-12-02): "the ship sprite flickers a little when shooting" - the original's: a shot starts on the ship's
  cell (a87 / a88 = the ship's), its first step writes the shot ($0A) there, its second the grid - the ship is gone
  until its own next step (~2.8 frames). gra8_view draws the ship anyway when its cell holds a shot or the grid and
  the main loop ran within a quarter frame (a death stops the loop: its grid and explosion stay the game's).
  Firing every 12 frames for 200: ship missing 10 frames on look = original, 0 smooth.
- Owner: the status line's pulsing is "hard to look at": setting text_colour (menu "Status line colour", Atari
  natives only), default steady = ANTIC 2 text at luminance $0C (atarilite::SetSteadyText - mode 2 lines only, the
  status line and the title's text; the droids' COLPF1 is untouched); cycling = the original.
- Shots in half cells (2026-12-02, owner: shots "bend" when moving sideways and firing; "I shot there so why didn't I
  hit?"). All three Gridrunners move the shot in half cells: two glyphs (C64 / VIC-20: 8 = the blob in the cell's
  lower half, 9 = upper; Atari: 9 lower, $0A upper), a glyph a step (C64 24 passes, Atari 32). The views tracked it by
  cells: the glide plus the glyph's own half-cell jump drew a sawtooth up to 12 px behind the game's shot (Atari:
  10 / 6 / 7 / 3 / 6 px a frame). Now glide::Track has a unit (pixels a step; 8 = cells) and gr64 / gr20 / gra8 track
  the shot in half cells (unit 4), drawn with the upper glyph: steady (Atari 6-7 px a frame), drawn within 0-5 px of
  the game's (look = original pictures of the same run, run-ahead 0): Atari mean -0.5, C64 2.0, VIC-20 0.5.
- The "bend" itself: the owner's settings (run_ahead 3, ship_ahead 0) draw the ship from the real game and the shots
  3 frames on - moving sideways, the shot appears where the ship will be (Atari: ship drawn at x 244, shot at 252)
  and the ship slides under it. ship_ahead = run_ahead draws both from one prediction.
- The original's rule (Atari, DrawDroids): a droid stepping into any non-grid cell - the shot's too - drops a row and
  turns; only the shot stepping into a droid kills (LookForBulletCollisions). A droid can "bounce off" a shot. The
  same in the C64 (b8935: any non-grid cell -> down a row, EOR #3) and VIC-20 (j179A) code. Owner: keep it.

## Enhanced mode (2026-12-02, owner: "move all of our Enhanced additions to their own section and have a toggle")
- retro8 emu::Enhanced(): setting enhanced (default on; native versions only - the emulated ones always "on", i.e.
  our controls as before). Off gates, each where it's read: Smooth() (look), AheadFrames() (run-ahead 0, so no ship
  run-ahead either), the pass clock and the free routine (original pace with the laser's slowdown), Piloted()
  (original ship steps), WatchSkip (no intro skips), SetSteadyText (cycling), LowLag() (input lag normal: 2 frames in
  flight, no just-in-time read) and UseGrid() - the stick then goes through PlainDirections: a plain 8-way joystick
  (past the dead zone, 45-degree sectors, held while pushed; the d-pad as before). The other settings keep their
  values, so on again = as they were.
- Menu: CONTROLS keeps the controller, dead zone, stick curve and buttons; ENHANCED has the switch, then the stick
  fast zone, ship control / curve / skip intros (Voidrunner), input lag, look, ship motion, run-ahead (+ ship),
  pace, laser slowdown, status line colour (Atari).
- Checked: enhanced=off vs every extra off by hand (look / pace / laser / run-ahead / ship control / skips / text /
  input lag) - 6 of 6 pictures byte-identical on GR C64, VIC-20, Atari and Voidrunner C64; on vs off differ; the
  plain stick moves the ship.
- Launcher: an emulated version with a native twin (same game and machine) is dropped from the panel (std::erase_if
  in the Versions build), so each panel lists our machines only (Voidrunner MSX, which had no twin, removed 2026-12-03).
  games8 names: natives plain, the emulated "..., emulated" (retro8 --list, window titles).

## 8-bit loudness (2026-12-02, owner: "normalise the volume across the 8bit games and reduce the volume generally")
- retro8 now calls volume::Init with the version id (was "retro8": unknown, gain 1 - every version as made). Measured
  (tools from C:\Tempest2k: loudness.py, BS.1770; 90 s busy play, busy_input.py 300 6000 11, --fn start / fire to
  begin, seconds 10-100), LUFS as made: GR VIC-20 -12.7, Matrix VIC-20 -13.5, Voidrunner C64 -15.0, GR C64 -15.5,
  Voidrunner C16 -21.1, Matrix C64 -22.8, Matrix C16 -22.9, GR Atari -23.0 (emulated twins within 0.6 dB, except
  atari800's Atari: -27.0; the emulated Matrix C16 run never left its loader - given the native's value).
- All brought to k8Bit = -23 LUFS (the quietest native's level: nothing of ours raised, the limiter never engaged).
  Gains: GR VIC-20 x0.31, Matrix VIC-20 x0.33, Voidrunner C64 x0.42, GR C64 x0.40, Voidrunner C16 x0.80, the
  rest ~x1. The rest of the collection stays at kTarget (-20.44), so the 8-bit games now sit ~2.5 dB under it.

## Gridrunner C64 "crash" = a phantom pause (2026-12-02)
- Owner: "the game crashed". The program ran on; the game sat in its own CheckForPausePressed ($8221-$822B: $C5 =
  $29, P, waits for P again - no pad can). Joystick port 1 shares CIA 1's port B with the keyboard rows, so the
  KERNAL's scan (in the IRQ) reads a held stick as keys; a steady stick always gives one key ($C5: down 57, right
  59, left 50, fire 60 - and the game only cares about P). P (row 1 = down, column 5) came from a stick that changed
  half-way through a scan: ours changed at frame ends only, and an IRQ under way across one let a light down-tap's
  release land mid-scan. A real C64 can do this too (rarely).
- Fix: c64lite holds a new stick back while an IRQ is under way (g_joy_next / g_joy_due, applied at its RTI; in the
  run-ahead's Snapshot / Restore, cleared by a LoadState). Found with the input log: retro8 --replay=<input log> (new)
  replays a session frame for frame (the owner's: identical cells and directions over 4200 frames, froze at the
  same tap); then states + cut replays: the 4-frame down tap at 3480 froze it, nothing else. Fixed: the session
  plays through, $C5 never $29; 30,000 frames of random taps: only the steady keys.
- Matrix C64 can't pause this way (its pause needs the Commodore key: row 5, not a joystick line); VIC-20 / C16 /
  Atari sticks aren't on keyboard rows read by a scan the games act on.
- tools/input_log.py over the owner's session (3,484 played frames): 117 moves by input, none by our controls alone,
  2 by the game (a death's placing) - the self-moving ship didn't show in it.

## Super Gridrunner Amiga (2026-12-03, owner: "match it as much as possible ... to the ST version")
- The disk: the owner's "Super Grid Runner.zip" (super-gridrunner-amiga.zip in the repo root, git-ignored): the Oracle
  crack, OFS: s/startup-sequence = type s/oracool, intro (the crackers'), s-gridrunner (116764 bytes: CODE + BSS 1).
  s-gridrunner is packed: its decruncher moves itself to $10000, unpacks the game (~61M cycles = ~430 PAL frames, the
  background colour flickering) and jumps to $2C08A; the game takes the machine over (DMACON / INTENA off) and needs
  no Kickstart or DOS after that. No disk access after loading: the crack bypassed the loader, so high scores aren't
  saved (ours to keep: the block at $5E4B4).
- Same source as the ST's, reassembled: 43,722 ST instructions align with the Amiga's (mostly at +$1BA76). Every ST
  address gridrunner.cpp / remaster*.cpp use mapped, each code site checked in both disassemblies:
  src/sgr/amiga_hooks.md (game state $62F5C, pointer $6CC62 / $6CC64, frames per draw $646A8, objects $5B454, entry
  lane draw $324B6, best level read $3450E, ...). Differences: triple-buffered screens ($64386 steps the buffer index
  $62C38, the interrupt switches the copper list), the game's interrupt = level 3 COPER from the copper at line $FF
  ($6C -> $62D74, INTENA $C010; it does the ST VBL's work in the same order), mouse from JOY0DAT (deltas, clamped
  0..318 / 0..254), left button CIA-A PRA bit 6, right POTGOR bit 10, no joystick; lowres 320 x 256, 4 planes $2800
  apart; play clips to lines $0A..$D2 (ST $0A..$AA: the Amiga's playfield is 40 lines taller); sound = the ST's 3-voice
  driver on Paula channels 0-2 (square-wave samples). Played in mono (owner, 2026-12-04): Paula hard-pans 0 left, 1 / 2
  right, and the game picks a voice by effect, so every explosion came from the left speaker (on the Deck).
- Tools: sgr.exe --ramdump=N:<file> (the ST's RAM after frame N) for the comparison; the decruncher was run by a
  scratch Musashi harness.
- Our machine: src/sgr/amiga.* (amiga::Machine, a cpu::Bus like st::Machine - cpu.h's Bus is the CPU's interface now;
  the ST's frames checked byte-identical after that change). A500: 512K chip + 512K slow at $C00000, no ROM (vectors
  -> an RTE stub at $F80000 until the game sets its own); the program loaded from the .adf (amiga::ReadAdf, OFS / FFS)
  as DOS would (hunks relocated into slow RAM, user mode). Agnus: PAL 312 x 227 colour clocks, the CPU a line at a
  time (454 cycles x speed); copper (line-granular: run to h $30, the line drawn, the CPU's line, copper to h $E2;
  WAIT / SKIP / MOVE, COPCON danger, restart at COP1LC each frame); blitter at once on BLTSIZE (area with shifts,
  masks, descending, inclusive / exclusive fill; line mode with octants, SING, texture), BLIT interrupt at once.
  Denise: lowres / hires, dual playfield, EHB, HAM, scroll, DIW / DDF (first pixel x = DDFSTRT * 2 + 17), 8 sprites
  with DMA (attached pairs). Paula: interrupts (levels 1-6), 4 DMA voices (latched on DMA on and at each loop, their
  interrupts), stereo (0 + 3 left, 1 + 2 right), mouse / pots. CIAs: timers A / B (E clock, one-shot, B counting A),
  TOD (A: frames, B: lines), ICR, keyboard (raw key -> SDR, SP interrupt). Canvas 352 x 286 lowres from beam x $71,
  line $1A; the game's window 320 x 256 at 16,18 in it.
- Test driver: build-amiga\amiga_test.exe <disk.adf | zip> --frames=N --shot=F:bmp [--canvas] --click=F[:len]
  --mouse=F:dx,dy[:len] --key=F:hex --wav=<file> --log=N (custom register writes). Checked: decrunch, LLAMASOFT
  PRESENTS, the Amiga title ("YAK SEZ: MINT SAUCE IS MURDER!", colour-cycling border), the level select (click at
  1300), level 1 (click at 1600; play from ~2500), the ship on the grid. (build-amiga\ = my second build folder while
  build\ was in use; git-ignored.)
- In sgr.exe (sgr.exe --amiga; the launcher's Super Gridrunner panel, Up / Down: ATARI ST / AMIGA - editions, the
  ST's cover for both, "game file missing" per edition): one loop for both machines (Play<M> in sgr_main.cpp; the
  ST's frames byte-identical after the change). gridrunner.cpp is a template over the machine with a Platform table
  (kSt / kAmiga: every address, the pointer's y limit 199 / 254, the name keyboard's top 80 / 100 - the Amiga's is
  20 lines lower: $2C6CE "subi.w #$64" against the ST's $50 -, the keys as ST scancodes / Amiga raw codes: RShift
  $61, LShift $60, Ctrl $63, LAlt $64, Space $40, Q $10, decoded at $6221C). So the Amiga has every control of the
  ST's: the grid stick and its tuning, nosecone flicks, martyrdom, the shortcut screens, name entry by pad or
  keyboard, 50 drawn frames a second in play (frames per draw $646A8 = 1, the 8x CPU in play: checked, the ship moves
  every frame), the entry lane hidden with the look-ahead (checked: snakes in the lane at y 5 hidden until ~1.5 s
  before they leave it; the look-ahead's copies cost ~0.27 ms a frame), restart where you died, rumble, save states
  (amiga::Machine::SaveState, round trip checked: identical frames after), STOCK AMIGA, the remaster with run-ahead
  (below). Its own settings (sgr_amiga_settings.txt: the ST's defaults and the owner's CRT++ tuning), states
  (states\sgr_amiga\), log.
- The remaster on the Amiga (2026-12-03): remaster.cpp's machine parts are templates (IndexAt, RunAhead,
  DrawInSandbox, DrawQueued, Return; st::Machine / amiga::Machine), the picture's height a setting (200 / 256: a
  1280 x 1024 target), colours given per line as ARGB (the ST's from LinePalettes; the Amiga records the 16 colour
  registers as each window line starts - copper rasters - amiga::Machine::LineColours, in its states: version 2).
  The sandbox decodes the Amiga's screen as 4 separate planes $2800 apart. remaster_grid.cpp has an address table per
  machine (amiga_hooks.md's): the Amiga's pass ends are "jsr $64386" / "bsr $64386" (the buffer step) - our end hook
  does EndFrame and then makes the call. The screen shown = BPL1PT at the window's first line (FrameBpl1).
  Checked: run-ahead 0 composes frames byte-identical to the plain ones (so every sprite image and position is
  right); ~14-26 items a frame, ~99% slid.
- The Amiga picture is the display window's top 240 lines (2026-12-03): the window is 256, but nothing draws below
  line 239 (the title's border ends there, play's HUD at 238; sampled every 50 frames over 12000; only the boot's
  decrunch bars fill all 256) - 256 left a black strip under every screen (the owner saw it under the title).
- High scores: the game keeps the table (the ST's HISCORES.COW layout, $216 bytes at $5E4B4, the best level byte
  at +$215) in RAM only; sgr.exe puts userdata\sgr_amiga\HISCORES.COW in once the game has unpacked and reached its
  title, and writes it when it changes outside play (checked: a name entered, restarted, the table back).
- Keyboard: a key waits for the program's handshake (CRA SPMODE pulsed) before the next - the game polls once a
  frame, so a key's press and release sent 20 lines apart lost the press. AmigaOS leaves CIA-A with DDRA $03 and PRA
  $FC (overlay off, the power LED bright): our machine starts so.
- Sound against PUAE (the title's drone: the game leaves a looped square wave at volume 60 - not a fault): Paula's
  voices averaged over each output sample (no point sampling), then the A500's fixed RC low-pass (4.4 kHz) and the
  LED filter (12 dB / octave Butterworth at 3.3 kHz, on while the LED is bright, as the game leaves it). Spectrum
  after that within ~1-2 dB of PUAE's (>2 kHz -19 / -20 dB, >4 kHz -32 / -31, >8 kHz -52 / -48); ours is 1.6x
  PUAE's level (one channel at full = 0.5 a side). Loudness in play -8.36 LUFS (61 s, fire held: the drone is loud;
  the ST's -17.7): volume.cpp's sgr_amiga entry evens it (x0.249).
- Emulated reference: retro8 --game=sgr_amiga (PUAE):
- Core: libretro/libretro-uae @ f239f064 (GPL-2), fetched by tools/get_third_party.sh into third_party/libretro-uae
  (git-ignored), built by `bash tools/build_cores.sh puae` (MinGW, LDFLAGS=-static) -> build/cores/puae_libretro.dll
  (17 MB; AROS Kickstart built in - no ROM needed). puae is in build_cores.sh's default list now. Not packaged yet.
- Image: super-gridrunner-amiga.zip in the repo root (= the owner's "Super Grid Runner.zip": "Super Grid Runner.adf", the
  Oracle crack - OFS, volume Oracle-Super-Gridrunner: s/startup-sequence = "type s/oracool", "intro", "s-gridrunner").
  *.zip is git-ignored. Also found as "Super Grid Runner.adf" loose.
- retro8: System::Amiga (games8: puae_libretro.dll, .adf / .ipf / .dms, "Amiga"); version sgr_amiga "Super Gridrunner
  (Amiga, emulated)", game "super_gridrunner" (no launcher panel has that id: retro8 --game=sgr_amiga only), pal_only.
  Options: puae_model A600OG, puae_kickstart aros, puae_video_standard PAL; SetCoreOptions: analog mouse off, physical
  mouse on, lores, crop off, floppy speed 100 (real), statusbar bottom_minimal, ports RetroPad x2.
- Why an A600 (ECS, 2M chip): AROS doesn't boot on 0.5M chip (A500OG: resets forever); on A500 (0.5M + 0.5M slow) /
  A500ECS (1M chip) AROS boots but its LoadSeg refuses s-gridrunner ("s-gridrunner: file is not executable" =
  ERROR_FILE_NOT_OBJECT; its protection bits are rwed, the hunk file is plain: CODE $71F8 longs + BSS 1, empty
  RELOC32) - with 2M it loads and runs.
- The crackers' intro (INTRO) jumps into Kickstart 1.3's ROM: on AROS an illegal instruction ($00F8 at $A54) and a
  reset, over and over. retro8 AmigaWithoutIntro: a copy of the unpacked .adf in the cache, "<name> (no intro).adf",
  with the startup-sequence's "\nintro\n" made "\n;ntro\n" (a comment; same length; the OFS data block's checksum
  recomputed). The zip is never changed.
- Input: the game is mouse-driven (as the ST's). retro8 AmigaMouse (ReadPad for System::Amiga): left stick -> mouse
  (sgr's ST tuning: 6.5 px/frame at full push, curve 2, dead zone 0.15; d-pad 1 px/frame), fire = left button, Start =
  right button; no RetroPad bits. lr_host gained SetMouseButtons (RETRO_DEVICE_ID_MOUSE_LEFT / RIGHT). Checked: --stick
  moves the ship right then up.
- Timeline (headless, from power on, intro skipped): AROS shell + "type s/oracool" text ~1200-2300; the decruncher's
  colour bars ~2400; "LLAMASOFT PRESENTS" ~2600, the GRID RUNNER logo drawn in ~2800-3000; title "PRESS FIRE TO BEGIN"
  ~3300 ("(C) 1982,1989 LLAMASOFT. CRACKED BY ORACLE 1990"); then the high-score table ("GRIDRUNNER GROOVY BLASTERS")
  and the attract demo (~5000) if nothing is pressed.
- To play: --fn=3400:fire:5 (title -> level select: "SELECT YOUR STARTING LEVEL", -/+ buttons, LET'S BLAST - the
  pointer starts over LET'S BLAST), --fn=3800:fire:5 (clicks it) -> "WARNING, EARTHSLIME! ENTERING LEVEL 1, READY" ->
  play from ~4400. Same screens as the ST.
- Frame rate in play: 25 fps, as the ST original - objects change on odd frames only (pixel diffs 5001..5015: 397 / 0 /
  326 / 0 / 823 / 0 ...; the logic is at 50 Hz, the picture every 2nd VBL).
- Sound: stereo from Paula (L and R differ: R often ~2x L), silent until the game starts (the shell part), peaks about
  -4 to -10 dBFS, no clipping; in play low sustained tones (FFT tops ~80-250 Hz) - the owner should listen to judge
  (--wav=<file>). Measured: logs via --wav, 44.1 kHz.
- Noise: PUAE prints "retro_vfs_file_open_impl ..." lines on stdout every frame or so (save-disk lookups) - redirect
  stdout in scripted runs.
- Not done: launcher (owner: not yet), packaging, our menu's VICE-only items (Video NTSC hidden by pal_only; Border
  choice shows but has no effect on PUAE).

## C16 timing: the DMA line's steal (2026-12-03)
- Owner: "fix the C16 NTSC timing" (Voidrunner C16 NTSC ran ~1.6% fast). Measured with test programs put in place of
  the game (the userdata cache's void_runner.prg, the same size - unzip keeps a cached file of the zip entry's size),
  run as voidrunner_c16 (VICE) and voidrunner_c16_native, --trace of a counter at $10-$12 each frame:
  - SEI + INC loop, screen on: ours gave the CPU ~200 cycles a frame more than VICE (NTSC 2190.2 vs 2165.3 loops,
    PAL 2869.2 vs 2843.2); screen blanked: exact (3557.55 vs 3557.54). So the screen's steals: VICE's DMA line
    takes (40 + 3) x 2 double-clock slots from the fetch cycle (ted-fetch.c) - c16lite took 40 more than a fetch line,
    VICE ~44 (4 x 50 DMA lines = 200). kDmaSteal = 44: NTSC 2165.32 vs 2165.34, PAL 2844.2 vs 2843.2.
  - + Voidrunner's raster chain (51 IRQs a frame, every 4 lines from 2, through the KERNAL's entry, the game's own
    PLA/TAY/PLA/TAX/PLA/RTI exit): ours then +0.33% NTSC, +0.24% PAL; one more cycle per interrupt taken matched the
    loop exactly (-0.07% / -0.03%) but made the game itself ~1% slow - left out.
- The game (Enhanced off, frames an enemy step, types 8 / 2, same start): NTSC 4.69 / 4.95 vs VICE 4.66 / 4.93 (was
  4.45 / 4.82), PAL 2.56 / 2.61 vs 2.55 / 2.61 (was 2.53 / 2.56). Enhanced (even pace, following) = the original pace
  (NTSC 4.10 / 4.97 vs 4.11 / 4.97; PAL 2.34 / 2.51 vs 2.35 / 2.51). VICE on NTSC boots slower: --press=300:b:10
  starts it (--fn=100:fire is too early). Matrix C16 (Plus/4, PAL) ~1% slower, as above. C64 machines untouched.

## Game speed (2026-12-04, owner: Matrix C64 "seems really fast ... the enemies are hard to keep up with")
- Measured first: Matrix C64 native runs at the original's speed. The lead squad's moves a second over the first
  level (start, then no input; same .prg): NTSC VICE 27.5, ours Enhanced off 27.4, on (even pace) 26.4; PAL 26.5 /
  26.6 / 25.6. NTSC is only ~3-4% faster than PAL. The squads step a cell every 2 frames (33 ms) - the game is fast.
- Setting game_speed_<id> (Enhanced, with the even pace; menu "Game speed (even pace)", 100% .. 70%): the pass
  clock's share times 1 / speed (SetPassClock's scale in c64lite / c16lite / atarilite / vic20lite; a following
  share - Voidrunner C64 - scaled too, truncated as before so 100% is unchanged). Out of the main loop (deaths, level
  intros) stays real time. Default games8::NativeSpeed: Matrix C64 0.9 (owner), the rest 1. Measured: 100% 26.4,
  90% 23.7, 80% 21.1 moves a second - exactly the share.
- (Matrix's title takes fire only at moments of its cycle - presses at 300 / 900 do nothing on NTSC, in VICE too.)
