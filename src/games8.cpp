// games8.cpp - see games8.h.
#include "games8.h"

namespace games8 {

const std::vector<Version>& All() {
  // Joystick: the C64 games read port 1 (Matrix: "stick port one"); PAL machines (the UK releases).
  // Matrix C64: the TOSEC tape "Matrix (1983)(Llamasoft)[a3].t64" (a packed 8 KB copy) hangs after RUN; matrix-c64.prg is
  // the original that mwenge's disassembly rebuilds (reference/matrix/orig/matrix.prg).
  static const std::vector<Version> v = {
      {"gridrunner_c64", "gridrunner", "Gridrunner (Commodore 64, emulated)", System::C64, {"gridrunner-c64.zip"},
       {{"vice_c64_model", "C64 PAL auto"}, {"vice_joyport", "1"}}},
      // Native (emulation++): the original program (mwenge's reference/gridrunner/orig/gridrunner.prg, 8449 bytes: a
      // relocator at $080D copies the game to $8000) on our 6502 in c64lite; joystick port 1 ($DC11).
      {"gridrunner_c64_native", "gridrunner", "Gridrunner (Commodore 64)", System::C64,
       {"gridrunner-c64.prg"}, {}, false, {}, true, 1},
      // VIC-20: the HES cartridge (owner's choice over Jeff's tape original, gridrunner-vic20.zip, 2026-11-28 - it starts
      // at once and feels better). 4 KB at $A000, "A0CBM" autostart: the tape program assembled at $A000 - 94%
      // identical once relocated; differs in its start-up, title ("BY JEFF MINTER! (C) 1982 H.E.S."), a dozen small
      // patches and 512 more bytes. A .prg loading at $A000 is attached as an $A000 cartridge by vice-libretro.
      // (Its own id, so the tape version's save states never load into it.)
      {"gridrunner_vic20_cart", "gridrunner", "Gridrunner (VIC-20, emulated)", System::Vic20,
       {"gridrunner-vic20-cart.prg"},
       {{"vice_vic20_model", "VIC20 PAL"}, {"vice_vic20_memory_expansions", "none"}}},
      // Native (emulation++): the same cartridge on our 6502 in vic20lite (the machine's real ROMs, VICE's copies).
      {"gridrunner_vic20_native", "gridrunner", "Gridrunner (VIC-20)", System::Vic20,
       {"gridrunner-vic20-cart.prg"}, {}, false, {}, true, 1},
      {"gridrunner_a8", "gridrunner", "Gridrunner (Atari 8-bit, emulated)", System::Atari8, {"gridrunner-atari8.zip", "gridrunner.xex"},
       {{"atari800_system", "800XL (64K)"}, {"atari800_internalbasic", "disabled"}, {"atari800_ntscpal", "PAL"}}},
      // Native (emulation++): the same disk booted on our 6502 in atarilite (an 800XL with AltirraOS); joystick 1.
      {"gridrunner_a8_native", "gridrunner", "Gridrunner (Atari 8-bit)", System::Atari8,
       {"gridrunner-atari8.zip"}, {}, false, {}, true, 1},
      {"matrix_c64", "matrix", "Matrix (Commodore 64, emulated)", System::C64, {"matrix-c64.prg"},
       {{"vice_c64_model", "C64 PAL auto"}, {"vice_joyport", "1"}}},
      // Native (emulation++): the same program on our 6502 in c64lite (as Gridrunner's); joystick port 1 ($DC01).
      {"matrix_c64_native", "matrix", "Matrix (Commodore 64)", System::C64, {"matrix-c64.prg"}, {}, false,
       {}, true, 1},
      {"matrix_vic20", "matrix", "Matrix (VIC-20, emulated)", System::Vic20, {"matrix-vic20.zip"},
       {{"vice_vic20_model", "VIC20 PAL"}, {"vice_vic20_memory_expansions", "auto"}}},
      // Native (emulation++): the same program (matrix.prg, $1201: an 8K expansion at $2000, SYS 8192) on our 6502 in
      // vic20lite - booted by the real ROMs, put in RAM at READY and RUN typed.
      {"matrix_vic20_native", "matrix", "Matrix (VIC-20)", System::Vic20, {"matrix-vic20.zip"}, {}, false,
       {}, true, 1},
      // Matrix C16 (Aaron Liddiment's 1986 conversion; our file has a 1988 crack header "CST"): its start copies the
      // program to $FD00 down, sized by the end-of-load pointer $9D/$9E - so a Plus/4 (64K) and a real LOAD (as a tape;
      // VICE's libretro build injects a .prg into RAM, leaving $9D/$9E unset, and it hangs after RUN).
      {"matrix_c16", "matrix", "Matrix (C16 / Plus/4, emulated)", System::C16, {"matrix-c16.zip"},
       {{"vice_plus4_model", "PLUS4 PAL"}, {"vice_joyport", "1"}}, true, {}, false, 1, /*pal_only*/ true},
      // Native (emulation++): the same program on our 6502 in c16lite as a Plus/4 (64K: its relocator copies it under
      // $FD00), the end-of-load pointer $9D / $9E set as a LOAD sets it; joystick port 1. PAL only (as VICE's).
      {"matrix_c16_native", "matrix", "Matrix (C16 / Plus/4)", System::C16, {"matrix-c16.zip"}, {}, false,
       {}, true, 1, /*pal_only*/ true},
      {"voidrunner_c16", "voidrunner", "Voidrunner (C16, emulated)", System::C16, {"voidrunner-c16.zip"},
       {{"vice_plus4_model", "C16 PAL"}, {"vice_joyport", "1"}}},
      // Native (emulation++): the same program (= mwenge's original) on our 6502 in c16lite (a C16: 16K, the real
      // ROMs); joystick port 1.
      {"voidrunner_c16_native", "voidrunner", "Voidrunner (C16)", System::C16, {"voidrunner-c16.zip"}, {},
       false, {}, true, 1},
      // Voidrunner C64 reads joystick port 2 (the C16 one port 1). PAL only: on an NTSC C64 its raster IRQ's once-a-frame
      // work (colour bars, sound, joystick read) runs every other frame - the bars blink at 30 Hz.
      {"voidrunner_c64", "voidrunner", "Voidrunner (Commodore 64, emulated)", System::C64, {"Voidrunner_C64_EN.zip"},
       {{"vice_c64_model", "C64 PAL auto"}, {"vice_joyport", "2"}}, false, {}, false, 1, /*pal_only*/ true},
      // Native (emulation++): the same tape's program on our 6502 in c64lite (the real ROMs); joystick port 2.
      {"voidrunner_c64_native", "voidrunner", "Voidrunner (Commodore 64)", System::C64,
       {"Voidrunner_C64_EN.zip"}, {}, false, {}, true, 2, /*pal_only*/ true},
      // Super Gridrunner on the Amiga (the Oracle crack's disk: its intro, then s-gridrunner), in PUAE on its built-in
      // AROS Kickstart: the reference for our own Amiga (sgr.exe plays the ST version). An A600 (ECS, 2M chip, PAL):
      // AROS doesn't boot in 0.5M, and with less than 2M its LoadSeg turns s-gridrunner down ("file is not
      // executable"); the intro is skipped (AmigaWithoutIntro: it calls Kickstart 1.3's ROM). Its game
      // ("super_gridrunner") has no launcher panel: retro8 --game=sgr_amiga only.
      // The mouse plays (as the ST's): the stick moves it, fire = its left button, Start = the right.
      {"sgr_amiga", "super_gridrunner", "Super Gridrunner (Amiga, emulated)", System::Amiga,
       {"super-gridrunner-amiga.zip", "Super Grid Runner.adf"},
       {{"puae_model", "A600OG"}, {"puae_kickstart", "aros"}, {"puae_video_standard", "PAL"}},
       false, {}, false, 1, /*pal_only*/ true},
  };
  return v;
}

const Version* Find(const std::string& id) {
  for (const Version& v : All())
    if (id == v.id) return &v;
  return nullptr;
}

const char* CoreDll(System s) {
  switch (s) {
    case System::C64: return "vice_x64sc_libretro.dll";
    case System::Vic20: return "vice_xvic_libretro.dll";
    case System::C16: return "vice_xplus4_libretro.dll";
    case System::Atari8: return "atari800_libretro.dll";
    case System::Spectrum: return "fuse_libretro.dll";
    case System::Amiga: return "puae_libretro.dll";
  }
  return "";
}

std::vector<std::string> ImageExts(System s) {
  if (s == System::Atari8) return {".atr", ".xex", ".atx", ".cas"};
  if (s == System::Spectrum) return {".tzx", ".tap", ".z80", ".sna"};
  if (s == System::Amiga) return {".adf", ".ipf", ".dms"};
  return {".prg", ".t64", ".d64", ".tap", ""};
}

bool FillBox(const Version& v, int pic_w, int pic_h, Box* box) {
  // Measured (tools/content_box.py) over a boot-to-attract run and a played one, 600..6000 frames each, PAL and NTSC
  // borderless pictures alike; the rest of the versions draw in all of theirs.
  static const struct { const char* id; Box box; } boxes[] = {
      {"gridrunner_c64", {320, 200, 0, 0, 320, 184}},          // 23 rows: the bottom zapper's is the last
      {"matrix_c64", {320, 200, 0, 0, 320, 184}},
      {"gridrunner_c64_native", {384, 272, 32, 36, 320, 184}},  // (c64lite's picture: the screen at 32, 36)
      {"matrix_c64_native", {384, 272, 32, 36, 320, 184}},
      {"matrix_c16_native", {384, 272, 32, 36, 320, 200}},   // (25 rows: the C16's grid is 2 rows taller)
      // 22 characters of 16: the zapper's lane on the left, the grid to the right edge - 16 black on the right to
      // balance it, and 5 above and below (owner); past the picture is black. The HES cartridge moves the screen
      // when play starts (LDA #$03 / STA $9000 at $AE01: the VIC's horizontal origin, NTSC 5 / PAL 12 by the KERNAL),
      // off VICE's borderless window - so VICE keeps a border (FillBorder) and the box is where the play screen is
      // (measured by matching the banner and grid against the native picture): NTSC small border 396 x 220, the
      // screen at 6, 18 (the title one column right, as on a TV); PAL (full border 448 x 284) would put it at -8, 48 -
      // half the zapper's lane is past the picture (a PAL VIC-20 with this NTSC cartridge: past the TV's edge).
      {"gridrunner_vic20_cart", {396, 220, 6, 13, 368, 178}},
      {"gridrunner_vic20_cart", {448, 284, 32, 43, 368, 178}},   // PAL with CartFixes (origin 10): measured
      {"gridrunner_vic20_native", {416, 232, 32, 19, 368, 178}},   // (vic20lite's picture: the screen at 32, 24)
      {"matrix_vic20_native", {416, 232, 32, 24, 352, 184}},   // (the whole 22 x 23 screen, as VICE's borderless)
      {"gridrunner_a8", {336, 240, 8, 24, 320, 176}},           // (the 320 x 192 playfield's top 22 rows)
      {"gridrunner_a8_native", {336, 240, 8, 24, 320, 176}},    // (atarilite's picture: as atari800's)
  };
  for (const auto& b : boxes)
    if (std::string(v.id) == b.id && b.box.pic_w == pic_w && b.box.pic_h == pic_h) { *box = b.box; return true; }
  return false;
}

uint16_t NativeFreeRoutine(const Version& v) {
  // Gridrunner VIC-20 (the HES cart): DrawLasers ($A445, entered by JMP from MaybeFireBulletsAndLasers at $A43C)
  // redraws the 17-cell vertical beam - each cell's screen address found by adding 22 a row in a loop - for every cell
  // the horizontal beam moves: through a sweep the game gets ~37 main-loop passes a frame instead of ~75, some frames
  // 1-7 (the ship and droids all but stop, then lurch). Same in VICE: it's the original's.
  if (std::string(v.id) == "gridrunner_vic20_native") return 0xA445;
  // Matrix VIC-20: the same in AnimateCamelsAndLaserZaps - every step of the horizontal laser's head redraws the
  // 19-cell vertical beam ($2683, b2683 in mwenge's disassembly; reached by JMP / branch inside it, so free until its
  // RTS), and the final step clears the beam and scans the whole grid for pods: through a sweep ~25 passes a frame
  // instead of ~68, some frames 9.
  if (std::string(v.id) == "matrix_vic20_native") return 0x2683;
  if (std::string(v.id) == "matrix_c64_native") return 0x86DF;   // (the C64's b86DF: the same routine, 19 rows)
  if (std::string(v.id) == "matrix_c16_native") return 0x16FF;   // (the C16's: the same routine, 21 rows)
  return 0;
}

constexpr int kVr16Pass = 205;   // (the pass log: 209 cycles a pass on average over busy PAL play, 199 NTSC; median 98)
// Matrix C64 at 90% (owner, 2026-12-04: "the enemies are hard to keep up with" - measured: the original's speed, ours
// within 4% of VICE; the squads step a cell every 2 frames). Every other version: the original's.
double NativeSpeed(const Version& v) { return std::string(v.id) == "matrix_c64_native" ? 0.9 : 1.0; }

bool NativePassClock(const Version& v, uint16_t* pc, int* cycles, bool* follow, uint16_t* exit) {
  if (follow) *follow = false;
  if (exit) *exit = 0;
  // Gridrunner VIC-20 (the HES cart): the main loop at $A208 (9 JSRs, JMP $AF57 -> JSR $AF2C, JMP $A208). Measured
  // over 5000 frames of busy play, the laser's redraw free: 216 cycles a pass typically, 228 on average (74 passes an
  // NTSC frame, 97 a PAL one) - 1 in 100 over 900, some 3,600 - 14,000.
  if (std::string(v.id) == "gridrunner_vic20_native") {
    *pc = 0xA208;
    *cycles = 228;
    return true;
  }
  // Gridrunner Atari 8-bit: MainGameLoop $3543 (9 JSRs, JMP back; everything steps by passes - the ship every 144,
  // the zappers 288, the droids 160, the laser's head 32). Over 6000 frames of busy play (two seeds), NTSC and PAL
  // alike: 370 cycles a pass on average (median 339; UpdatePods' screen scan up to ~3,000) - 51 passes an NTSC frame.
  if (std::string(v.id) == "gridrunner_a8_native") {
    *pc = 0x3543;
    *cycles = 370;
    return true;
  }
  // Matrix VIC-20: MainGameLoop $2343 (7 JSRs, JMP back; everything steps by passes - the ship and zappers on
  // frameControlCounter, 256 passes round). Measured over 5300 frames of busy play, the laser's redraw free: 254
  // machine cycles a pass on average, NTSC and PAL alike (66.7 passes an NTSC frame, 87 PAL); median 235.
  if (std::string(v.id) == "matrix_vic20_native") {
    *pc = 0x2343;
    *cycles = 254;
    return true;
  }
  // Matrix C64: MainGameLoop $83C4. Over 5300 busy frames, the laser's redraw free: the game's own work 188 cycles a
  // pass on average (median 171), NTSC and PAL alike - the KERNAL IRQ's time left out: c64lite keeps it real (it
  // grows several-fold while the stick is held: joystick port 1 reads as keys - the game slows as on the hardware).
  if (std::string(v.id) == "matrix_c64_native") {
    *pc = 0x83C4;
    *cycles = 188;
    return true;
  }
  // Matrix C16 (Aaron Liddiment's conversion): its main loop $135D (8 JSRs: the C64's 7 + a colour cycle). Over
  // 10,600 busy PAL frames (two seeds), the laser's redraw free: 297 cycles a pass on average (median 269), the same
  // on both seeds - fixed, as the C64's.
  if (std::string(v.id) == "matrix_c16_native") {
    *pc = 0x135D;
    *cycles = 297;
    return true;
  }
  // Voidrunner C64: its main loop $6350 (4 JSRs - ships every 64 passes, shots 24, enemies 48 - and the life-over
  // check). Very uneven: median 98 cycles a pass, 1 in 100 over 2,300 (the enemy batch: up to 15,948), 1 to 80
  // passes a frame. A pass's cost follows how much is alive (2 to 3 times over a game), so no one share fits: a
  // fixed one ran busy play 13-17% fast or slow by seed. The share follows the game (c64lite: the mean of the last
  // 384 passes, starting at 222) - the original's speed, busy or not, evenly paced. The enemy batch passes reach
  // ~25,000 cycles (every 288 passes in a full field) - all in the share (c64lite: following, a pass is out of the
  // loop only past 60,000 cycles or at the exit, $6361: the life's or level's end - its time real from there).
  if (std::string(v.id) == "voidrunner_c64_native") {
    *pc = 0x6350;
    *cycles = 222;
    if (follow) *follow = true;
    if (exit) *exit = 0x6361;
    return true;
  }
  // Voidrunner C16 (the original the C64 one converts): its main loop $3310 (the same 4 JSRs - ships every 96 passes,
  // shots 32, enemies 48), as uneven; the share follows the game as the C64's (starting at kVr16Pass) - its enemy
  // batch passes ~16,000 cycles every 288 passes, in the share too; the exit $3321 (playerIsAlive set).
  if (std::string(v.id) == "voidrunner_c16_native") {
    *pc = 0x3310;
    *cycles = kVr16Pass;
    if (follow) *follow = true;
    if (exit) *exit = 0x3321;
    return true;
  }
  return false;
}

std::vector<CartFix> CartFixes(const Version& v) {
  // Gridrunner's HES cartridge (a US, NTSC release) moves the screen one column left when play starts: LDA #$03 /
  // STA $9000 at $AE01 - the NTSC KERNAL's origin 5 less 2. On PAL (origin 12) that 3 throws it far left (half the
  // zapper's lane and the banner's G past even VICE's full picture): PAL gets 12 - 2 = 10 (owner 2026-11-29).
  if (std::string(v.id) == "gridrunner_vic20_cart") return {{0xAE02, 0x03, 0x0A}};
  return {};
}

const char* FillBorder(const Version& v, bool ntsc) {
  if (std::string(v.id) == "gridrunner_vic20_cart") return ntsc ? "small" : "disabled";
  return "maximum";
}

int StickPulse(const Version& v) {
  (void)v;
  return 4;   // (per-version values as they're measured)
}

bool PlayerPos(const Version& v, uint16_t* x_addr, uint16_t* y_addr) {
  const std::string id = v.id;
  if (id == "gridrunner_c64" || id == "gridrunner_c64_native") {   // previousX/YPosition (the ship's cell)
    *x_addr = 0x0B;
    *y_addr = 0x0C;
    return true;
  }
  if (id == "gridrunner_vic20_cart" || id == "gridrunner_vic20_native") {   // oldXPos / oldYPos (the ship's cell)
    *x_addr = 0x08;
    *y_addr = 0x07;
    return true;
  }
  if (id == "voidrunner_c64" || id == "voidrunner_c64_native") {   // the lead ship's column / row (slot 0)
    *x_addr = 0x659C;
    *y_addr = 0x65A0;
    return true;
  }
  if (id == "voidrunner_c16" || id == "voidrunner_c16_native") {
    *x_addr = 0x3558;
    *y_addr = 0x355C;
    return true;
  }
  if (id == "gridrunner_a8" || id == "gridrunner_a8_native") {   // previousX/YPosition
    *x_addr = 0x81;
    *y_addr = 0x82;
    return true;
  }
  if (id == "matrix_c64" || id == "matrix_c64_native" || id == "matrix_vic20" || id == "matrix_vic20_native") {   // previousShipX/YPosition
    *x_addr = 0x0A;
    *y_addr = 0x0B;
    return true;
  }
  if (id == "matrix_c16" || id == "matrix_c16_native") {   // ($16 / $17: the C16 conversion's previousShipX/YPosition)
    *x_addr = 0x16;
    *y_addr = 0x17;
    return true;
  }
  return false;
}

// Matrix C16 enhanced: everything but the zappers drawn as the game draws it, from run-ahead's picture - and the game
// moves a lot in a frame (a shot ~20 px), so a wrong guess shows: ship steps shown then taken back in 800 busy frames
// 19 at run-ahead 3, 1 at 1, 0 at 0. Owner (2026-12-02): 1 "feels best".
bool OwnRunAhead(const Version& v, const char** key, int* frames) {
  if (std::string(v.id) == "matrix_c16_native") {
    *key = "run_ahead_matrix_c16";
    *frames = 1;
    return true;
  }
  return false;
}

// Matrix C16: the name entry ($2D2C..) shows "TIME" at $0E6F (screen codes 84 73 77 69); its loop reads the stick
// many times a frame, so a 1-frame press moves the cursor once (right: ~6 frames a move) or changes the letter once
// (up / down: 8 frames, scrolled). The grid stick held a push 8 frames (the ship never moves there): 2 moves (owner).
bool TapScreen(const Version& v, uint8_t (*peek)(uint16_t)) {
  const std::string id = v.id;
  if (id == "matrix_c16" || id == "matrix_c16_native")
    return peek(0x0E6F) == 84 && peek(0x0E70) == 73 && peek(0x0E71) == 77 && peek(0x0E72) == 69;
  return false;
}

bool NativePilot(const Version& v) {
  return std::string(v.id) == "voidrunner_c64_native" || std::string(v.id) == "voidrunner_c16_native";
}

// Voidrunner C16: the background dots (UpdateOscilloscopeState, $1028 - the star tile's dot effects, nothing else)
// stepped by the play IRQ's JSR at $31A9 (CheckInputAndPlaySound) once a frame - at 60 Hz NTSC, "really fast"
// (owner). It writes (mwenge's disassembly, lines 105-520) its own variables $1015-$12D7, the tile $3C78-$3CF7
// (startOfDynamicCharset) and zpFA - and $FF15 = 0, which it does either way. GetRandomValue's pointer $1171 is
// shared with the sound (PlaySomeSounds, CheckJoystick1): left to advance as ever. Skipping the call instead freed
// its IRQ time for the main loop: the game ran faster (~800 bytes of RAM apart after 3000 frames). The title's call
// ($2C4E) is left alone.
bool NativeSlowable(const Version& v, SlowRule* rule) {
  if (std::string(v.id) == "voidrunner_c16_native") {
    *rule = {0x31A9, 0x31AC, {{0x00FA, 0x00FA}, {0x1015, 0x1170}, {0x1172, 0x12D7}, {0x3C78, 0x3CF7}}, 4};
    return true;
  }
  return false;
}

// Voidrunner C64: out of the main loop ($6350) for the title, the start of a game and each level (~24 s: "ENTER
// <name> LEVEL", the wipe, the field, the formation flying in - delay loops and IRQ countdowns), a death
// ($4F02 != 0 until the explosion is over: not skipped - fire is held through deaths) and GAME OVER (the lives
// digit $6534 = $2F, "0" - 1: not skipped, it goes back to the title).
// After the explosion the death path takes the lives digit down (DEC $6534 at $6390) and replays the formation's
// arrival (~2 s: not skipped - measured 60-100 frames out of play); the level-complete path leaves it alone.
bool Skip(const Version& v, SkipRule* rule) {
  if (std::string(v.id) == "voidrunner_c64_native") {
    *rule = {0x4F02, 0x6534, 0x2F, 0x45C0};   // ($45C0: set with $4F02 = 2 by the level's end, $45AC; cleared at $63A8)
    return true;
  }
  // Voidrunner C16 (mwenge's names): playerIsAlive $1F29 (non-zero: this life is over - killed, or the level done),
  // LivesLeftText $34EE (the digit: $2F after the last), levelIsComplete $15CC; the death path DECs the digit at
  // $335E and replays the formation's arrival (RestartLevel).
  if (std::string(v.id) == "voidrunner_c16_native") {
    *rule = {0x1F29, 0x34EE, 0x2F, 0x15CC};
    return true;
  }
  return false;
}

const char* SystemName(System s) {
  switch (s) {
    case System::C64: return "Commodore 64";
    case System::Vic20: return "VIC-20";
    case System::C16: return "Commodore 16";
    case System::Atari8: return "Atari 8-bit";
    case System::Spectrum: return "ZX Spectrum";
    case System::Amiga: return "Amiga";
  }
  return "";
}

}  // namespace games8
