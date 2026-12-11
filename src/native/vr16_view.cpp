// vr16_view.cpp - see vr16_view.h (vr64_view.cpp at the C16's addresses).
#include "vr16_view.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>

#include "c16lite.h"
#include "glide.h"
#include "vr_smooth.h"

namespace vr16view {
namespace {

constexpr int kCols = 40, kRows = 24, kCells = kCols * kRows;
constexpr uint16_t kScreen = 0x0C00, kColors = 0x0800, kMainLoop = 0x3310;
constexpr int kShips = 4, kShots = 4, kEnemies = 32;
constexpr int kFirstShot = kShips, kFirstEnemy = kShips + kShots, kObjects = kFirstEnemy + kEnemies;
enum Kind { kShip, kShot, kEnemy };
Kind KindOf(int i) { return i < kFirstShot ? kShip : i < kFirstEnemy ? kShot : kEnemy; }
const double kFirstStep[] = {1.6, 0.55, 0.8};   // frames a step (then: as measured)

// The laser ($2096, every $C0 passes): a background-colour band one entry of the raster table ($2C65: 4 lines, half
// a character row) tall, stepping down entry $2086 (0..47, wrapping) in colour $2088[entry & 7], the entry's own
// value kept in $2094 ($FF: none yet). Every few steps it drops a zap at $2087: that entry flashes (luminance $2093,
// hue $2088[$2093 & 7])
// for 7 steps ($2093 7..1; its value kept in $2095) and kills a ship on its row. Smooth look: the laser glides
// (leading - it's a hazard: drawn arriving where the game puts it), its colour fading from step to step; the zap
// flashes as the game flashes it (a warning: faded, it read as appearing late - owner). The track after the
// objects' (so in the snapshots).
constexpr int kLaser = kObjects;
glide::Track g_tracks[kObjects + 1];
glide::Shown g_shown[kObjects];
glide::Track g_ship_from[kShips];
bool g_ship_from_on = false;
double g_ship_back = 0;
double g_shown_clock = -1;
// The smooth look's shared parts (vr_smooth.h, as vr64_view): the enemies' cadence (in the snapshots), their
// last-seen look, and the background's dots (in the snapshots). The C16's: the dot effects run from the frame's IRQ
// (UpdateDynamicCharset, mwenge's disassembly), plotting into the tile at $3C78 (the set at $3C00) - one line a dot
// from the first level on (a2CFE), colour $FF16.
using vrsmooth::Look;
vrsmooth::Cadence g_cadence;
Look g_look[kEnemies];
vrsmooth::Steady g_steady[kEnemies];   // (the enemies at a steady speed: display state)
constexpr double kLookHold = vrsmooth::kLookHold;
constexpr uint16_t kCharset = 0x3C00, kTile = 0x3C78;   // (characters $0F..$1E)
vrsmooth::Dots g_dots;
int g_fine = 1;

// Direct ship control (see vr64_view.h): the pilot's state, plain data (in the snapshots with the tracks).
constexpr uint16_t kJoyRead = 0x3751;   // the mover's LDA $2F81 (AD 81 2F) -> LDA #dirs (A9 xx EA)
constexpr int kMovePasses = 96;          // the mover runs every 96 passes ($373B)
constexpr int kHist = 256;              // passes of position history (drawn at any moment of the last frames)
constexpr float kOffAxis = 0.3f;         // a push within ~17 degrees of an axis moves along it
struct Pilot {
  bool valid = false;
  int gx = 0, gy = 0;                   // the lead's cell at the last pass
  int sdx = 0, sdy = 0;                 // the step we asked for at the last pass
  int bx = 0, by = 0;                   // refused one way on an axis (held at the cell while pushed that way)
  float px = 0, py = 0;                 // the lead's position (cells)
  // each axis's motion since the last pass (what was drawn past it): moving at v (share of full push), or settling
  // (s) onto cell t at share v
  struct Axis { float v = 0, t = 0; bool s = false; } ax, ay;
  int n = 0, at = 0;                    // history: count, next slot
  // (dt: since the pass before, 0 = after a gap; vx, vy: the velocity from it on, cells a frame - a settling axis
  // (sx / sy) stops on its cell tx / ty)
  struct Sample { double clock; float x, y, dt, vx, vy, tx, ty; bool sx, sy; } hist[kHist];
  double dt_sum = 0;                    // the history's dts: passes a frame = counted / dt_sum
  int dt_n = 0;
  float full = 0;                       // cells a frame at full push, at the last pass
};
Pilot g_pilot, g_ship_pilot;
bool g_pilot_on = false;
float g_vx = 0, g_vy = 0;
// the stick read for the picture being drawn (SetLive), and how far past the moment shown to draw the ship
bool g_live_on = false;
float g_live_vx = 0, g_live_vy = 0;
double g_live_lead = 0;

int Sign(int v) { return (v > 0) - (v < 0); }

// The stick's shares (-1..1 each), clamped, a push near an axis along it: the smaller share eased in from kOffAxis
// of the larger (0 there, all of it on the diagonal) - a sideways push a little off level crept the ships up or down
// (owner: they "drifted up").
void Ease(float* vx, float* vy) {
  *vx = std::clamp(*vx, -1.f, 1.f);
  *vy = std::clamp(*vy, -1.f, 1.f);
  float& minor = std::fabs(*vx) < std::fabs(*vy) ? *vx : *vy;
  const float major = std::max(std::fabs(*vx), std::fabs(*vy));
  if (major > 0) {
    const float r = std::fabs(minor) / major;
    minor = r <= kOffAxis ? 0.f : minor * ((r - kOffAxis) / (1 - kOffAxis)) / r;
  }
}
// One axis's motion by `top` cells of full push (settling: up to its cell).
void Move(float& pos, const Pilot::Axis& a, float top) {
  if (a.s) pos += std::clamp(a.t - pos, -a.v * top, a.v * top);
  else pos += a.v * top;
}
// The stick steers one axis from here: pushed = that share of full speed; let go = on at top speed to the cell it
// is moving into, and stop there (the ship rests on the game's grid, where its shots start - settling to the NEAREST
// cell pulled it back up to half a cell: the bounce on stopping; at half speed, the C16's slow top speed took up to 5
// frames: it floated on by itself); refused that way (block) = stopped. `ahead`: cells at full push the pictures
// show past the game (SetLive's lead) - let go, it stops at the cell past where they have drawn it (the one before:
// a step back).
void Steer(float pos, Pilot::Axis& a, float stick, int block, float ahead) {
  if (block) {
    a = {};
  } else if (stick != 0) {
    a = {stick, 0, false};
  } else if (!a.s && a.v != 0) {
    const float shown = pos + a.v * ahead;
    a = {1.f, a.v > 0 ? std::ceil(shown - 1e-4f) : std::floor(shown + 1e-4f), true};
  } else if (!a.s && pos != std::round(pos)) {   // (resting off the grid: onto the nearest cell)
    a = {0.5f, std::round(pos), true};
  }
  if (a.s && pos == a.t) a = {};
}

void PilotPass(double clock) {
  uint8_t* m = c16lite::RamW();
  const bool patched = m[kJoyRead] == 0xA9 && m[kJoyRead + 2] == 0xEA;
  const bool orig = m[kJoyRead] == 0xAD && m[kJoyRead + 1] == 0x81 && m[kJoyRead + 2] == 0x2F;
  Pilot& p = g_pilot;
  if (!g_pilot_on || (!patched && !orig)) {   // (off, or not the game's code there)
    if (patched) m[kJoyRead] = 0xAD, m[kJoyRead + 1] = 0x81, m[kJoyRead + 2] = 0x2F;
    p.valid = false;
    return;
  }
  if (orig) m[kJoyRead] = 0xA9, m[kJoyRead + 2] = 0xEA;
  const int gx = m[0x3558], gy = m[0x355C];
  if (!p.valid) {
    p = Pilot{};
    p.valid = true;
    p.px = float(gx);
    p.py = float(gy);
  } else if (gx != p.gx + p.sdx || gy != p.gy + p.sdy) {
    if (gx == p.gx && gy == p.gy) {   // the step refused: stay on the cell, pushing that way does nothing
      if (p.sdx) p.px = float(gx), p.bx = p.sdx, p.ax = {};
      if (p.sdy) p.py = float(gy), p.by = p.sdy, p.ay = {};
    } else {                          // the game put the ship somewhere itself (a new life, a new wave)
      p.px = float(gx);
      p.py = float(gy);
      p.bx = p.by = 0;
      p.ax = p.ay = {};
    }
  }
  if (gx != p.gx) p.bx = 0;
  if (gy != p.gy) p.by = 0;
  // The time since the last pass, and the game's passes a frame lately (its speed: a full push is a cell every 96
  // passes). The move goes by time at that rate, not by passes: passes bunch (none while the frame's raster IRQ does
  // its half-a-frame of work), and moving by them made the drawn ship lurch through each frame.
  const Pilot::Sample& last = p.hist[(p.at - 1 + kHist) % kHist];
  const float since = p.n ? std::max(0.f, float(clock - last.clock)) : 0.f;
  // (out of the loop a while - a death's explosion, a new life, a level: not in the rate; the move goes on for up to
  // a frame of it, as PilotAt drew it - none, and the ship stepped back from there when the loop came back)
  const float dt = since > 0.5f ? 0.f : since;
  const float move_dt = std::min(since, 1.f);
  const Pilot::Sample& gone = p.hist[p.at];   // (the slot this pass takes)
  if (p.n == kHist && gone.dt > 0) p.dt_sum -= gone.dt, --p.dt_n;
  if (dt > 0) p.dt_sum += dt, ++p.dt_n;
  const float rate = p.dt_n >= 16 && p.dt_sum > 0 ? float(p.dt_n / p.dt_sum) : 50.f;   // passes a frame
  const float top = rate / kMovePasses * move_dt;   // cells at full push in this pass's time
  // This pass's move: the motion drawn since the last pass (the stick read now only steers from here on - moving by
  // it at once stepped the ship back from where it had been drawn when the push eased or let go), then the stick
  // steers (a refusal lifts when it turns away).
  float vx = g_vx, vy = g_vy;
  Ease(&vx, &vy);
  if (p.bx && !(vx * float(p.bx) > 0)) p.bx = 0;
  if (p.by && !(vy * float(p.by) > 0)) p.by = 0;
  Move(p.px, p.ax, top);
  Move(p.py, p.ay, top);
  // the velocity on from here (drawn past the last pass: none run while the frame's IRQ works)
  const float full = rate / kMovePasses;
  const float ahead = g_live_on ? full * float(g_live_lead) : 0.f;
  Steer(p.px, p.ax, vx, p.bx, ahead);
  Steer(p.py, p.ay, vy, p.by, ahead);
  p.full = full;
  const bool sx = p.ax.s, sy = p.ay.s;
  const float ux = p.ax.v * full, uy = p.ay.v * full;
  // the game keeps the lead on the screen (columns 0..39, rows 0..23: it refuses the whole step otherwise), and the
  // position never more than a cell from the game's
  p.px = std::clamp(p.px, std::max(0.f, float(gx) - 1), std::min(39.f, float(gx) + 1));
  p.py = std::clamp(p.py, std::max(0.f, float(gy) - 1), std::min(23.f, float(gy) + 1));
  const int dx = Sign(int(std::lround(p.px)) - gx), dy = Sign(int(std::lround(p.py)) - gy);
  // the mover's joystick (active low: up 1, down 2, left 4, right 8); a step now: its count run out this pass
  const int dirs = (dy < 0 ? 1 : 0) | (dy > 0 ? 2 : 0) | (dx < 0 ? 4 : 0) | (dx > 0 ? 8 : 0);
  m[kJoyRead + 1] = uint8_t(~dirs);
  if (dirs) m[0x373B] = 1, m[0x373C] = 1;
  p.gx = gx;
  p.gy = gy;
  p.sdx = dx;
  p.sdy = dy;
  p.hist[p.at] = {clock, p.px, p.py, dt, ux, uy, p.ax.t, p.ay.t, sx, sy};
  p.at = (p.at + 1) % kHist;
  p.n = std::min(p.n + 1, kHist);
}

// The pilot's position at `clock` (between the passes either side; before the history: its first).
bool PilotAt(const Pilot& p, double clock, float* x, float* y) {
  if (!p.valid || !p.n) return false;
  const Pilot::Sample* prev = nullptr;
  for (int k = 0; k < p.n; ++k) {   // newest first
    const Pilot::Sample& s = p.hist[(p.at - 1 - k + kHist) % kHist];
    if (s.clock <= clock) {
      // past the last pass: as the stick read for this picture steers it (SetLive) - over the usual gap only (the
      // frame's IRQ work, the lead); the game out of its loop longer (a death, a level) is drawn as it stopped
      if (!prev && g_live_on && clock - s.clock <= g_live_lead + 0.6) {
        const float t = float(clock - s.clock);
        float lx = g_live_vx, ly = g_live_vy;
        Ease(&lx, &ly);
        auto on = [&](float pos, Pilot::Axis a, float stick, int block, int g, float lim) {
          if (block && !(stick * float(block) > 0)) block = 0;
          Steer(pos, a, stick, block, p.full * float(g_live_lead));
          Move(pos, a, p.full * t);
          return std::clamp(pos, std::max(0.f, float(g) - 1), std::min(lim, float(g) + 1));
        };
        *x = on(p.px, p.ax, lx, p.bx, p.gx, 39.f);
        *y = on(p.py, p.ay, ly, p.by, p.gy, 23.f);
        return true;
      }
      if (!prev) {   // past the last pass: on at its velocity (a settling axis up to its cell), up to a frame
        const float t = float(std::min(clock - s.clock, 1.0));
        auto on = [&](float v, float u, float to, bool settling) {
          if (!settling) return v + u * t;
          return v + std::clamp(to - v, -u * t, u * t);
        };
        *x = std::clamp(on(s.x, s.vx, s.tx, s.sx), 0.f, 39.f);   // (the lead's limits, as PilotPass)
        *y = std::clamp(on(s.y, s.vy, s.ty, s.sy), 0.f, 23.f);
        return true;
      }
      const double span = prev->clock - s.clock;
      const float f = span > 0 ? float((clock - s.clock) / span) : 1.f;
      *x = s.x + (prev->x - s.x) * f;
      *y = s.y + (prev->y - s.y) * f;
      return true;
    }
    prev = &s;
  }
  *x = prev->x;
  *y = prev->y;
  return true;
}

bool CellOf(int i, int* x, int* y) {
  const uint8_t* m = c16lite::RamW();
  int cx = 0, cy = 0;
  switch (KindOf(i)) {
    case kShip:
      if (m[0x3560 + i] & 0x80) return false;
      cx = m[0x3558 + i];
      cy = m[0x355C + i];
      break;
    case kShot: {
      const int k = i - kFirstShot;
      cx = m[0x388A + k];
      cy = m[0x388E + k];
      if (cx == 0xFF) return false;
      break;
    }
    case kEnemy: {
      const int k = i - kFirstEnemy;
      cx = m[0x13A2 + k];
      cy = m[0x13C2 + k];
      if (cx & 0x80) return false;
      break;
    }
  }
  if (cx >= kCols || cy >= kRows) return false;
  *x = cx;
  *y = cy;
  return true;
}

// (an enemy's type: $13E2 + k)
double EnemyStep(int k, bool live, int x, int y) {
  return vrsmooth::EnemyStep(g_cadence, g_tracks[kFirstEnemy + k], k, c16lite::RamW()[0x13E2 + k],
                             c16lite::SyncCount(), live, x, y);
}

void Observe(double clock) {
  vrsmooth::ObserveDots(g_dots, c16lite::RamW() + kTile, clock);
  vrsmooth::CadencePass(g_cadence, clock, c16lite::SyncCount());
  PilotPass(clock);
  for (int i = 0; i < kObjects; ++i) {
    int x = 0, y = 0;
    const bool live = CellOf(i, &x, &y);
    glide::Observe(g_tracks[i], live, x, y, clock, kFirstStep[KindOf(i)], nullptr, 8,
                   KindOf(i) == kEnemy ? EnemyStep(i - kFirstEnemy, live, x, y) : 0.0);
  }
  const uint8_t* m = c16lite::RamW();
  static const glide::Lead kLaserLane{0, 47, 0, 0};
  glide::Observe(g_tracks[kLaser], m[0x2094] != 0xFF && m[0x2086] < 48, m[0x2086], 0, clock, 3.3, &kLaserLane);
}

// The picture's background by raster line (c16lite::BgFn), set up by Render: the table's entries start at the
// frame's $FF15 writes (the chain's 51), each in its table colour - the laser's and the zap's entries
// in the colours they hide - then the zap and the gliding laser on top (edges blended by how much of a line they
// cover). The chain shows table entry e (colorSequence, $2C65 + e) in write slot e - 1 (entry 0 isn't shown), and
// its writes lag the RAM by up to a frame (the laser just stepped: still in the previous entry's slot). Read as
// slot = entry, the game's own band stayed showing beside the glide - two lasers (owner, 2026-12-03).
struct Band { float y0, y1; uint32_t rgb; };
uint16_t g_entry_line[64];
int g_entries = 0;
uint32_t g_entry_rgb[64];
Band g_bands[2];
int g_nbands = 0;

uint32_t Mix(uint32_t a, uint32_t b, float f) {
  auto ch = [&](int sh) {
    const float va = float(a >> sh & 255), vb = float(b >> sh & 255);
    return uint32_t(std::lround(va + (vb - va) * f)) << sh;
  };
  return ch(16) | ch(8) | ch(0);
}
float EntryY(float e) {   // a fractional entry's raster line
  const int k = std::clamp(int(e), 0, g_entries - 2);
  return g_entry_line[k] + (g_entry_line[k + 1] - g_entry_line[k]) * (e - float(k));
}
void LineBg(int line, uint32_t* rgb) {
  if (line < g_entry_line[0] || line >= g_entry_line[g_entries - 1]) return;
  int k = 0;
  while (k + 1 < g_entries && g_entry_line[k + 1] <= line) ++k;
  uint32_t c = g_entry_rgb[k];
  for (int b = 0; b < g_nbands; ++b) {
    const Band& d = g_bands[b];
    const float cover = std::clamp(std::min(float(line + 1), d.y1) - std::max(float(line), d.y0), 0.f, 1.f);
    if (cover > 0) c = Mix(c, d.rgb, cover);
  }
  *rgb = c;
}

// Set up LineBg for the picture at `clock`; false: the table isn't showing (no chain this frame).
bool SetUpLaser(double clock) {
  const uint16_t* w = nullptr;
  const uint8_t* wv = nullptr;
  const int n = c16lite::BgWriteLines(&w, &wv);
  g_entries = 0;   // (the chain's: an IRQ every 4 lines from line 2, entries 0..49, then black at the 51st)
  for (int i = 0; i < n && g_entries < 51; ++i) g_entry_line[g_entries++] = w[i];
  if (g_entries < 51) return false;
  const uint8_t* m = c16lite::RamW();
  auto rgb = [&](int k) { return c16lite::Rgb(m[0x2088 + (k & 7)]); };
  // (the colours as written: the table in RAM has been rotated for the next frame by now)
  for (int k = 0; k < g_entries; ++k) g_entry_rgb[k] = c16lite::Rgb(wv[k]);
  g_nbands = 0;
  const glide::Track& t = g_tracks[kLaser];
  if (t.live && t.cx < 48) {
    if (t.cx >= 1) g_entry_rgb[t.cx - 1] = c16lite::Rgb(m[0x2094]);
    // (the step before, if the writes haven't caught up yet: its own colour back - from the table in RAM, a
    // gradient entry maybe one rotation on, for that one frame)
    const int prev = (t.cx + 47) % 48;
    if (prev >= 1 && wv[prev - 1] == m[0x2088 + (prev & 7)] && m[0x2C65 + prev] != wv[prev - 1])
      g_entry_rgb[prev - 1] = c16lite::Rgb(m[0x2C65 + prev]);
    float x = 0, y = 0;
    glide::PosAt(t, clock, &x, &y);
    const float e = std::clamp(x / 8, 0.f, 47.f);
    const int k = int(e);
    const float f = e - float(k);
    if (e >= 1) g_bands[g_nbands++] = {EntryY(e - 1), EntryY(e), Mix(rgb(k), rgb(k + 1), f)};
  }
  const int zap = m[0x2087], flash = m[0x2093];
  if (flash && zap >= 1 && zap < 48) {
    g_entry_rgb[zap - 1] = c16lite::Rgb(m[0x2095]);
    // (shown: the colour of $2093 + 1 - the count is taken down after the write: its luminance x 16 + $2088[it & 7])
    const int f = flash + 1;
    const Band z{float(g_entry_line[zap - 1]), float(g_entry_line[zap]),
                 c16lite::Rgb(((f << 4) & 0x70) | m[0x2088 + (f & 7)])};
    if (g_nbands) {   // (under the laser)
      g_bands[1] = g_bands[0];
      g_bands[0] = z;
      g_nbands = 2;
    } else {
      g_bands[g_nbands++] = z;
    }
  }
  return true;
}

// The background the game puts back where a thing was: its star pattern.
uint8_t StarChar(int x, int y) { return uint8_t(c16lite::RamW()[0x3411 + (y & 3)] + (x & 3)); }
uint8_t ScreenChar(int cell) { return c16lite::RamW()[kScreen + cell]; }
uint8_t ScreenColor(int cell) { return c16lite::RamW()[kColors + cell]; }

bool g_swap[40 * 25];
bool g_bg[40 * 25];     // (set by SwapCell: the cell shows the background - its dots drawn by us)
int g_blank = -1;       // an empty character (the tile's cells drawn with it), -1: the game's tile drawn
bool SwapCell(int cell, uint8_t* ch, uint8_t* col) {
  if (cell >= kCells) return false;
  const bool bg = g_swap[cell] || *ch == StarChar(cell % kCols, cell / kCols);
  g_bg[cell] = bg && g_blank >= 0;
  if (!g_swap[cell] && !(bg && g_blank >= 0)) return false;
  *ch = g_blank >= 0 ? uint8_t(g_blank) : StarChar(cell % kCols, cell / kCols);
  if (g_swap[cell]) *col = 8;   // (a swapped cell: the star pattern's colour - the C16's carries luminance too)
  return true;
}

}  // namespace

void Install() {
  Reset();
  c16lite::SetObserver(Observe, kMainLoop);
}

void SetPilot(bool on, float vx, float vy) {
  g_pilot_on = on;
  g_vx = vx;
  g_vy = vy;
}

void SetLive(bool on, float vx, float vy, double lead) {
  g_live_on = on;
  g_live_vx = vx;
  g_live_vy = vy;
  g_live_lead = std::clamp(lead, 0.0, 1.0);
}

void Reset() {
  g_pilot = Pilot{};
  g_cadence = vrsmooth::Cadence{};
  for (Look& l : g_look) l = Look{};
  for (vrsmooth::Steady& s : g_steady) s = vrsmooth::Steady{};
  g_dots = vrsmooth::Dots{};
  for (glide::Track& t : g_tracks) t = glide::Track{};
  for (glide::Shown& s : g_shown) s = glide::Shown{};
  g_shown_clock = -1;
}

// (the tracks, then the pilot, then the enemies' cadence and the dots)
constexpr size_t kDotsAt = sizeof g_tracks + sizeof(Pilot) + sizeof(vrsmooth::Cadence);
constexpr size_t kSnap = kDotsAt + sizeof(vrsmooth::Dots);
void Snapshot(std::vector<uint8_t>& out) {
  out.resize(kSnap);
  std::memcpy(out.data(), g_tracks, sizeof g_tracks);
  std::memcpy(out.data() + sizeof g_tracks, &g_pilot, sizeof(Pilot));
  std::memcpy(out.data() + sizeof g_tracks + sizeof(Pilot), &g_cadence, sizeof(vrsmooth::Cadence));
  std::memcpy(out.data() + kDotsAt, &g_dots, sizeof(vrsmooth::Dots));
}
void Restore(const std::vector<uint8_t>& in) {
  if (in.size() != kSnap) return;
  std::memcpy(g_tracks, in.data(), sizeof g_tracks);
  std::memcpy(&g_pilot, in.data() + sizeof g_tracks, sizeof(Pilot));
  std::memcpy(&g_cadence, in.data() + sizeof g_tracks + sizeof(Pilot), sizeof(vrsmooth::Cadence));
  std::memcpy(&g_dots, in.data() + kDotsAt, sizeof(vrsmooth::Dots));
}

void SetShipFrom(const std::vector<uint8_t>* tracks, double frames_back) {
  g_ship_from_on = tracks && tracks->size() == kSnap;
  if (!g_ship_from_on) return;
  std::memcpy(g_ship_from, tracks->data(), sizeof g_ship_from);   // (the ships are the first tracks)
  std::memcpy(&g_ship_pilot, tracks->data() + sizeof g_tracks, sizeof(Pilot));
  g_ship_back = frames_back;
}

void Reconcile(const std::vector<uint8_t>& old_tracks) {
  if (old_tracks.size() != kSnap || g_shown_clock < 0) return;
  const glide::Track* old_t = reinterpret_cast<const glide::Track*>(old_tracks.data());
  for (int i = 0; i < kObjects; ++i) glide::Correct(g_shown[i], old_t[i], g_tracks[i], g_shown_clock);
}

void Render(lr::Frame& out, double clock) {
  if (g_shown_clock >= 0) {
    const double dt = clock - g_shown_clock;
    for (glide::Shown& s : g_shown) glide::Decay(s, dt);
  }
  g_shown_clock = clock;
  struct Draw { int i; uint8_t ch, col; };
  Draw draws[kObjects];
  int nd = 0;
  std::fill(std::begin(g_swap), std::end(g_swap), false);
  static bool tracked[40 * 25];
  std::fill(std::begin(tracked), std::end(tracked), false);
  for (int i = 0; i < kObjects; ++i)
    if (g_tracks[i].live) tracked[g_tracks[i].cy * kCols + g_tracks[i].cx] = true;
  // The ships: drawn as the game draws them (character $E0 + state, colour $382E + k: the lead green, the rest red) - the
  // formation's cells are side by side, and mid-move a slot's last cell shows the next ship along - and the ship
  // characters around them hidden. Each only while the screen shows a ship character within a cell of its track (as
  // vr64view: through a death or a level's start the tracks kept the ships - GitHub issue 4).
  auto ship_char = [](int x, int y) {
    return x >= 0 && x < kCols && y >= 0 && y < kRows && (ScreenChar(y * kCols + x) & 0xF8) == 0xE0;
  };
  for (int i = 0; i < kShips; ++i) {
    const glide::Track& t = g_tracks[i];
    if (!t.live || (c16lite::RamW()[0x3560 + i] & 0x80)) continue;
    bool seen = false;
    for (int dy = -1; dy <= 1; ++dy)
      for (int dx = -1; dx <= 1; ++dx) seen |= ship_char(t.cx + dx, t.cy + dy);
    if (!seen) continue;
    for (int dy = -1; dy <= 1; ++dy)
      for (int dx = -1; dx <= 1; ++dx)
        if (ship_char(t.cx + dx, t.cy + dy)) g_swap[(t.cy + dy) * kCols + t.cx + dx] = true;
    draws[nd++] = {i, uint8_t(0xE0 + c16lite::RamW()[0x3560 + i]), c16lite::RamW()[0x382E + i]};
  }
  for (int i = kFirstShot; i < kObjects; ++i) {
    const glide::Track& t = g_tracks[i];
    if (!t.live) {
      if (KindOf(i) == kEnemy) g_look[i - kFirstEnemy] = Look{};
      continue;
    }
    const int cell = t.cy * kCols + t.cx;
    const uint8_t ch = ScreenChar(cell);
    if (ch == StarChar(t.cx, t.cy) || g_swap[cell]) {   // (nothing there as itself: hit, not drawn yet)
      if (KindOf(i) == kEnemy) {   // (an enemy: as it last looked, for a moment - vr_smooth.h)
        const Look& l = g_look[i - kFirstEnemy];
        if (l.seen >= 0 && clock - l.seen <= kLookHold) draws[nd++] = {i, l.ch, l.col};
      }
      continue;
    }
    g_swap[cell] = true;
    draws[nd++] = {i, ch, ScreenColor(cell)};
    if (KindOf(i) == kEnemy) g_look[i - kFirstEnemy] = {ch, ScreenColor(cell), clock};
    // The game moves a thing and draws it in its next cell mid-pass; its position is read at the next pass - at a
    // frame's end the screen may show it a step ahead of its track: the same character next to it, in a cell no
    // tracked thing has, is that (hidden: the glide brings it there)
    for (int dy = -1; dy <= 1; ++dy)
      for (int dx = -1; dx <= 1; ++dx) {
        const int nx = t.cx + dx, ny = t.cy + dy;
        if ((!dx && !dy) || nx < 0 || nx >= kCols || ny < 0 || ny >= kRows) continue;
        const int c = ny * kCols + nx;
        if (!tracked[c] && ScreenChar(c) == ch) g_swap[c] = true;
      }
  }
  // the dots ours: the tile's cells drawn with an empty character, the dots after (vr_smooth.h)
  g_blank = g_dots.have && g_dots.ok ? vrsmooth::BlankChar(c16lite::RamW() + kCharset) : -1;
  std::fill(std::begin(g_bg), std::end(g_bg), false);
  c16lite::RenderScreen(out, SwapCell, SetUpLaser(clock) ? LineBg : nullptr);
  out.scale = 1;
  if (g_fine > 1) vrsmooth::Finer(out, g_fine);
  if (g_blank >= 0)   // (the dots' colour: $FF16 on each line)
    vrsmooth::DrawDots(out, g_dots, clock, g_bg, c16lite::kScreenX, c16lite::kScreenY,
                       [](int py) { return c16lite::Rgb(c16lite::RowReg(py, 1)); });
  // Direct control: the ships at the pilot's position - the lead there, each other ship its cell plus the lead's
  // offset from the lead's cell, turned as the mover turns its steps ($372F + k: low bits flip up / down and left /
  // right, high bits swap the axes)
  const Pilot& pilot = g_ship_from_on ? g_ship_pilot : g_pilot;
  float lead_x = 0, lead_y = 0;
  const double ship_clock = (g_ship_from_on ? clock - g_ship_back : clock) + (g_live_on ? g_live_lead : 0.0);
  const bool piloted = g_pilot_on && PilotAt(pilot, ship_clock, &lead_x, &lead_y);
  // enemies first, then shots, the ships last (on top)
  for (int n = nd - 1; n >= 0; --n) {
    const Draw& d = draws[n];
    float x = 0, y = 0;
    if (KindOf(d.i) == kShip && piloted) {
      const uint8_t* m = c16lite::RamW();
      float ox = lead_x - float(m[0x3558]), oy = lead_y - float(m[0x355C]);
      const uint8_t mode = m[0x372F + d.i];
      if (mode & 0x0F) {
        if (mode & 0x03) oy = -oy;
        if (mode & 0x0C) ox = -ox;
      }
      if (mode & 0xF0) std::swap(ox, oy);
      x = (float(m[0x3558 + d.i]) + ox) * 8;
      y = (float(m[0x355C + d.i]) + oy) * 8;
    } else if (KindOf(d.i) == kShip && g_ship_from_on && glide::Near(g_ship_from[d.i], g_tracks[d.i], 3)) {
      glide::PosAt(g_ship_from[d.i], clock - g_ship_back, &x, &y);
    } else {
      const int k = d.i - kFirstEnemy;
      if (KindOf(d.i) != kEnemy || !vrsmooth::SteadyAt(g_steady[k], g_cadence, g_tracks[d.i], k,
                                                       c16lite::RamW()[0x13E2 + k], clock, &x, &y))
        glide::PosAt(g_tracks[d.i], clock, &x, &y);
      x += g_shown[d.i].ox;
      y += g_shown[d.i].oy;
    }
    c16lite::DrawGlyphFine(out, x, y, d.ch, d.col);
  }
}

void SetFine(int scale) { g_fine = std::clamp(scale, 1, 8); }

}  // namespace vr16view
