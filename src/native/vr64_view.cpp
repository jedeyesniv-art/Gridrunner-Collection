// vr64_view.cpp - see vr64_view.h.
#include "vr64_view.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>

#include "c64lite.h"
#include "glide.h"

namespace vr64view {
namespace {

constexpr int kCols = 40, kRows = 24, kCells = kCols * kRows;
constexpr uint16_t kScreen = 0x0400, kMainLoop = 0x6350;
constexpr int kShips = 4, kShots = 4, kEnemies = 32;
constexpr int kFirstShot = kShips, kFirstEnemy = kShips + kShots, kObjects = kFirstEnemy + kEnemies;
enum Kind { kShip, kShot, kEnemy };
Kind KindOf(int i) { return i < kFirstShot ? kShip : i < kFirstEnemy ? kShot : kEnemy; }
const double kFirstStep[] = {1.75, 0.66, 1.3};   // frames a step (then: as measured)

// The laser ($506F, every $C0 passes): a background-colour band one entry of the raster table ($5C98: 4 lines, half
// a character row) tall, stepping down entry $505F (0..47, wrapping) in colour $5061[entry & 7], the entry's own
// value kept in $506D ($FF: none yet). Every few steps it drops a zap at $5060: that entry flashes $5061[$506C & 7]
// for 7 steps ($506C 7..1; its value kept in $506E) and kills a ship on its row. Smooth look: the laser glides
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

bool CellOf(int i, int* x, int* y) {
  const uint8_t* m = c64lite::Ram();
  int cx = 0, cy = 0;
  switch (KindOf(i)) {
    case kShip:
      if (m[0x65A4 + i] & 0x80) return false;
      cx = m[0x659C + i];
      cy = m[0x65A0 + i];
      break;
    case kShot: {
      const int k = i - kFirstShot;
      cx = m[0x68CB + k];
      cy = m[0x68CF + k];
      if (cx == 0xFF) return false;
      break;
    }
    case kEnemy: {
      const int k = i - kFirstEnemy;
      cx = m[0x4396 + k];
      cy = m[0x43B6 + k];
      if (cx & 0x80) return false;
      break;
    }
  }
  if (cx >= kCols || cy >= kRows) return false;
  *x = cx;
  *y = cy;
  return true;
}

void Observe(double clock) {
  for (int i = 0; i < kObjects; ++i) {
    int x = 0, y = 0;
    const bool live = CellOf(i, &x, &y);
    glide::Observe(g_tracks[i], live, x, y, clock, kFirstStep[KindOf(i)]);
  }
  const uint8_t* m = c64lite::Ram();
  static const glide::Lead kLaserLane{0, 47, 0, 0};
  glide::Observe(g_tracks[kLaser], m[0x506D] != 0xFF && m[0x505F] < 48, m[0x505F], 0, clock, 5.1, &kLaserLane);
}

// The picture's background by raster line (c64lite::BgFn), set up by Render: the table's entries start at the
// frame's $D021 writes (from line 48: the chain's 51), each in its table colour - the laser's and the zap's entries
// in the colours they hide - then the zap and the gliding laser on top (edges blended by how much of a line they
// cover).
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
  const int n = c64lite::BgWriteLines(&w);
  g_entries = 0;
  for (int i = 0; i < n && g_entries < 51; ++i)
    if (w[i] >= 48) g_entry_line[g_entries++] = w[i];
  if (g_entries < 51) return false;
  const uint8_t* m = c64lite::Ram();
  auto rgb = [&](int k) { return c64lite::Rgb(m[0x5061 + (k & 7)]); };
  for (int k = 0; k < g_entries; ++k) g_entry_rgb[k] = c64lite::Rgb(m[0x5C98 + k]);
  g_nbands = 0;
  const glide::Track& t = g_tracks[kLaser];
  if (t.live && t.cx < 48) {
    g_entry_rgb[t.cx] = c64lite::Rgb(m[0x506D]);
    float x = 0, y = 0;
    glide::PosAt(t, clock, &x, &y);
    const float e = std::clamp(x / 8, 0.f, 47.f);
    const int k = int(e);
    const float f = e - float(k);
    g_bands[g_nbands++] = {EntryY(e), EntryY(e + 1), Mix(rgb(k), rgb(k + 1), f)};
  }
  const int zap = m[0x5060], flash = m[0x506C];
  if (flash && zap < 48) {
    g_entry_rgb[zap] = c64lite::Rgb(m[0x506E]);
    const Band z{float(g_entry_line[zap]), float(g_entry_line[zap + 1]),
                 // (shown: the colour of $506C + 1 - the count is taken down after the write)
                 rgb(flash + 1)};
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
uint8_t StarChar(int x, int y) { return uint8_t(c64lite::Ram()[0x6450 + (y & 3)] + (x & 3)); }
uint8_t ScreenChar(int cell) { return c64lite::Ram()[kScreen + cell]; }
uint8_t ScreenColor(int cell) { return uint8_t(c64lite::Peek(uint16_t(0xD800 + cell)) & 0x0F); }

bool g_swap[40 * 25];
bool SwapCell(int cell, uint8_t* ch, uint8_t* col) {
  if (cell >= kCells || !g_swap[cell]) return false;
  *ch = StarChar(cell % kCols, cell / kCols);
  *col = 8;
  return true;
}

}  // namespace

void Install() {
  Reset();
  c64lite::SetObserver(Observe, kMainLoop);
}

void Reset() {
  for (glide::Track& t : g_tracks) t = glide::Track{};
  for (glide::Shown& s : g_shown) s = glide::Shown{};
  g_shown_clock = -1;
}

void Snapshot(std::vector<uint8_t>& out) {
  const uint8_t* p = reinterpret_cast<const uint8_t*>(g_tracks);
  out.assign(p, p + sizeof g_tracks);
}
void Restore(const std::vector<uint8_t>& in) {
  if (in.size() == sizeof g_tracks) std::memcpy(g_tracks, in.data(), sizeof g_tracks);
}

void SetShipFrom(const std::vector<uint8_t>* tracks, double frames_back) {
  g_ship_from_on = tracks && tracks->size() == sizeof g_tracks;
  if (!g_ship_from_on) return;
  std::memcpy(g_ship_from, tracks->data(), sizeof g_ship_from);   // (the ships are the first tracks)
  g_ship_back = frames_back;
}

void Reconcile(const std::vector<uint8_t>& old_tracks) {
  if (old_tracks.size() != sizeof g_tracks || g_shown_clock < 0) return;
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
  // The ships: drawn as the game draws them ($66E6: character $E0 + state, slot 0 green, the rest red) - the
  // formation's cells are side by side, and mid-move a slot's last cell shows the next ship along - and every ship
  // character on screen hidden.
  for (int c = 0; c < kCells; ++c)
    if ((ScreenChar(c) & 0xF8) == 0xE0) g_swap[c] = true;
  for (int i = 0; i < kShips; ++i)
    if (g_tracks[i].live && !(c64lite::Ram()[0x65A4 + i] & 0x80))
      draws[nd++] = {i, uint8_t(0xE0 + c64lite::Ram()[0x65A4 + i]), uint8_t(i == 0 ? 5 : 2)};
  for (int i = kFirstShot; i < kObjects; ++i) {
    const glide::Track& t = g_tracks[i];
    if (!t.live) continue;
    const int cell = t.cy * kCols + t.cx;
    const uint8_t ch = ScreenChar(cell);
    if (ch == StarChar(t.cx, t.cy) || g_swap[cell]) continue;   // (nothing there as itself: hit, not drawn yet)
    g_swap[cell] = true;
    draws[nd++] = {i, ch, ScreenColor(cell)};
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
  c64lite::RenderScreen(out, SwapCell, SetUpLaser(clock) ? LineBg : nullptr);
  // enemies first, then shots, the ships last (on top)
  for (int n = nd - 1; n >= 0; --n) {
    const Draw& d = draws[n];
    float x = 0, y = 0;
    if (KindOf(d.i) == kShip && g_ship_from_on && g_ship_from[d.i].live) {
      glide::PosAt(g_ship_from[d.i], clock - g_ship_back, &x, &y);
    } else {
      glide::PosAt(g_tracks[d.i], clock, &x, &y);
      x += g_shown[d.i].ox;
      y += g_shown[d.i].oy;
    }
    c64lite::DrawGlyph(out, int(std::lround(x)), int(std::lround(y)), d.ch, d.col);
  }
}

}  // namespace vr64view
