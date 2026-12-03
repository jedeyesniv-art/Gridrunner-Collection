// amiga_test: runs Super Gridrunner (Amiga) on amiga::Machine headless, for tests.
//   amiga_test <disk.adf | .zip with one> --frames=N [--shot=F:file.bmp] [--canvas] [--log=N]
//              [--mouse=F:dx,dy[:frames]] [--click=F[:frames]] [--rclick=F] [--key=F:rawkey] [--wav=file]
// --shot writes the display window (or the whole canvas with --canvas).
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include "amiga.h"
#include "cpu.h"
#include "unzip.h"

namespace {

std::vector<uint8_t> ReadFile(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return std::vector<uint8_t>(std::istreambuf_iterator<char>(f), {});
}

void SaveBmp(const uint32_t* px, int stride, int x0, int y0, int w, int h, const std::string& path) {
  FILE* f = std::fopen(path.c_str(), "wb");
  if (!f) return;
  const int row = w * 3, pad = (4 - row % 4) % 4, size = 54 + (row + pad) * h;
  uint8_t hdr[54] = {'B', 'M'};
  auto put = [&](int o, uint32_t v) { for (int i = 0; i < 4; ++i) hdr[o + i] = uint8_t(v >> (8 * i)); };
  put(2, size), put(10, 54), put(14, 40), put(18, w), put(22, h);
  hdr[26] = 1, hdr[28] = 24;
  std::fwrite(hdr, 1, 54, f);
  for (int y = h - 1; y >= 0; --y) {
    for (int x = 0; x < w; ++x) {
      const uint32_t c = px[(y0 + y) * stride + x0 + x];
      const uint8_t bgr[3] = {uint8_t(c), uint8_t(c >> 8), uint8_t(c >> 16)};
      std::fwrite(bgr, 1, 3, f);
    }
    const uint8_t z[3] = {};
    std::fwrite(z, 1, pad, f);
  }
  std::fclose(f);
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) return std::fprintf(stderr, "amiga_test <disk.adf|zip> --frames=N ...\n"), 1;
  std::string disk = argv[1];
  int frames = 300;
  bool canvas = false;
  std::map<int, std::string> shots;
  struct Ev { int kind; int dx, dy, len; };
  std::multimap<int, Ev> events;
  std::string wav;
  int log = 0;
  int trace0 = -1, trace1 = -1;
  std::vector<uint32_t> trace_addrs;
  for (int i = 2; i < argc; ++i) {
    std::string a = argv[i];
    auto val = [&](const char* k) { return a.rfind(k, 0) == 0 ? a.c_str() + std::strlen(k) : nullptr; };
    if (const char* v = val("--frames=")) frames = std::atoi(v);
    else if (const char* v = val("--shot=")) { const char* c = std::strchr(v, ':'); if (c) shots[std::atoi(v)] = c + 1; }
    else if (a == "--canvas") canvas = true;
    else if (const char* v = val("--log=")) log = std::atoi(v);
    else if (const char* v = val("--wav=")) wav = v;
    else if (const char* v = val("--trace=")) {   // F0:F1:hexaddr,hexaddr (words, chip RAM)
      std::sscanf(v, "%d:%d", &trace0, &trace1);
      const char* c = std::strchr(std::strchr(v, ':') + 1, ':');
      for (const char* q = c ? c + 1 : nullptr; q && *q;) { trace_addrs.push_back(uint32_t(std::strtoul(q, nullptr, 16))); q = std::strchr(q, ','); if (q) ++q; }
    }
    else if (const char* v = val("--mouse=")) {
      int f = 0, dx = 0, dy = 0, len = 1;
      std::sscanf(v, "%d:%d,%d:%d", &f, &dx, &dy, &len);
      events.insert({f, {0, dx, dy, len}});
    } else if (const char* v = val("--click=")) {
      int f = 0, len = 3;
      std::sscanf(v, "%d:%d", &f, &len);
      events.insert({f, {1, 0, 0, len}});
    } else if (const char* v = val("--rclick=")) {
      events.insert({std::atoi(v), {2, 0, 0, 3}});
    } else if (const char* v = val("--key=")) {
      int f = 0, k = 0;
      std::sscanf(v, "%d:%x", &f, &k);
      events.insert({f, {3, k, 0, 3}});
    }
  }
  std::vector<uint8_t> adf = ReadFile(disk);
  if (adf.size() > 4 && adf[0] == 'P' && adf[1] == 'K') {
    std::string zerr;
    adf.clear();
    for (auto& e : unzip::ReadAll(disk, &zerr))
      if (e.name.size() > 4 && _stricmp(e.name.c_str() + e.name.size() - 4, ".adf") == 0) { adf = std::move(e.data); break; }
    if (adf.empty()) return std::fprintf(stderr, "zip: no .adf (%s)\n", zerr.c_str()), 1;
  }
  std::map<std::string, std::vector<uint8_t>> files;
  std::string err;
  if (!amiga::ReadAdf(adf, &files, &err)) return std::fprintf(stderr, "%s\n", err.c_str()), 1;
  for (auto& [n, d] : files) std::fprintf(stderr, "disk: %s %zu\n", n.c_str(), d.size());
  auto prog = files.find("/s-gridrunner");
  if (prog == files.end()) return std::fprintf(stderr, "no s-gridrunner on the disk\n"), 1;
  static amiga::Machine m;
  if (!m.LoadProgram(prog->second, &err)) return std::fprintf(stderr, "%s\n", err.c_str()), 1;
  m.log_custom = log;
  std::vector<float> all_audio;
  int mouse_dx = 0, mouse_dy = 0, mouse_left = 0, buttons_until[2] = {0, 0};
  int key_frames = 0;
  uint8_t key = 0;
  std::vector<std::pair<int, Ev>> moving;
  for (int f = 0; f < frames; ++f) {
    for (auto [it, end] = events.equal_range(f); it != end; ++it) {
      const Ev& e = it->second;
      if (e.kind == 0) moving.push_back({e.len, e});
      else if (e.kind == 1) buttons_until[0] = f + e.len;
      else if (e.kind == 2) buttons_until[1] = f + e.len;
      else if (e.kind == 3) m.KeyEvent(uint8_t(e.dx), true), key = uint8_t(e.dx), key_frames = 3;
    }
    int dx = 0, dy = 0;
    for (auto& [left, e] : moving) if (left > 0) dx += e.dx, dy += e.dy, --left;
    const uint8_t b = uint8_t((f < buttons_until[0] ? 2 : 0) | (f < buttons_until[1] ? 1 : 0));  // (bit 1 left)
    m.MouseInput(dx, dy, b);
    if (key_frames > 0 && --key_frames == 0) m.KeyEvent(key, false);
    m.RunFrame();
    if (!wav.empty()) all_audio.insert(all_audio.end(), m.Audio().begin(), m.Audio().end());
    m.Audio().clear();
    if (f + 1 >= trace0 && f + 1 <= trace1) {
      std::fprintf(stderr, "t %d bpl1 %06X", f + 1, m.FrameBpl1());
      for (uint32_t a : trace_addrs) std::fprintf(stderr, " %X=%04X", a, m.Ram()[a] << 8 | m.Ram()[a + 1]);
      std::fprintf(stderr, "\n");
    }
    if (auto s = shots.find(f + 1); s != shots.end()) {
      if (canvas) SaveBmp(m.Frame(), amiga::kCanvasW, 0, 0, amiga::kCanvasW, amiga::kCanvasH, s->second);
      else SaveBmp(m.Frame(), amiga::kCanvasW, m.WindowX(), m.WindowY(), m.WindowW(), m.WindowH(), s->second);
      std::fprintf(stderr, "frame %d: pc %06X window %d,%d %dx%d\n", f + 1, cpu::Get(cpu::PC), m.WindowX(),
                   m.WindowY(), m.WindowW(), m.WindowH());
    }
  }
  if (!wav.empty()) {
    FILE* w = std::fopen(wav.c_str(), "wb");
    const uint32_t n = uint32_t(all_audio.size()), bytes = n * 2;
    uint8_t h[44] = {'R', 'I', 'F', 'F'};
    auto put32 = [&](int o, uint32_t v) { for (int i = 0; i < 4; ++i) h[o + i] = uint8_t(v >> (8 * i)); };
    auto put16 = [&](int o, uint16_t v) { h[o] = uint8_t(v), h[o + 1] = uint8_t(v >> 8); };
    put32(4, 36 + bytes);
    std::memcpy(h + 8, "WAVEfmt ", 8);
    put32(16, 16), put16(20, 1), put16(22, 2), put32(24, 48000), put32(28, 48000 * 4), put16(32, 4), put16(34, 16);
    std::memcpy(h + 36, "data", 4);
    put32(40, bytes);
    std::fwrite(h, 1, 44, w);
    for (float s : all_audio) {
      const int16_t v = int16_t(std::max(-1.f, std::min(1.f, s)) * 32767);
      std::fwrite(&v, 2, 1, w);
    }
    std::fclose(w);
  }
  std::fprintf(stderr, "ran %d frames, pc %06X\n", frames, cpu::Get(cpu::PC));
  std::map<int, int> top;
  for (auto& [r, n] : m.custom_writes) std::fprintf(stderr, "  $DFF%03X x%d\n", r, n);
  return 0;
}
