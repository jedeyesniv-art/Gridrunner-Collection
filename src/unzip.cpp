// unzip.cpp - see unzip.h. The central directory, then each local entry: method 0 (stored) or 8 (deflate, zlib raw).
#include "unzip.h"

#include <algorithm>
#include <cctype>
#include <fstream>

#include "zlib.h"

namespace fs = std::filesystem;

namespace unzip {

std::vector<Entry> ReadAll(const fs::path& zip, std::string* err) {
  std::vector<Entry> out;
  std::ifstream f(zip, std::ios::binary);
  if (!f) { *err = "can't open " + zip.string(); return out; }
  const std::vector<uint8_t> d((std::istreambuf_iterator<char>(f)), {});
  auto u16 = [&](size_t i) { return uint32_t(d[i] | d[i + 1] << 8); };
  auto u32 = [&](size_t i) { return u16(i) | u16(i + 2) << 16; };
  size_t eocd = std::string::npos;
  for (size_t i = d.size() >= 22 ? d.size() - 22 : 0; i + 22 <= d.size(); --i) {
    if (u32(i) == 0x06054b50) { eocd = i; break; }
    if (i == 0) break;
  }
  if (eocd == std::string::npos) { *err = zip.string() + " is not a zip"; return out; }
  size_t p = u32(eocd + 16);
  for (uint32_t n = u16(eocd + 10); n > 0 && p + 46 <= d.size() && u32(p) == 0x02014b50; --n) {
    const uint32_t method = u16(p + 10), csize = u32(p + 20), usize = u32(p + 24), local = u32(p + 42);
    const uint32_t nlen = u16(p + 28);
    Entry e;
    e.name.assign(reinterpret_cast<const char*>(&d[p + 46]), nlen);
    p += 46 + nlen + u16(p + 30) + u16(p + 32);
    if (e.name.empty() || e.name.back() == '/') continue;   // a folder
    if (local + 30 > d.size() || u32(local) != 0x04034b50) { *err = "bad entry " + e.name; return {}; }
    const size_t at = local + 30 + u16(local + 26) + u16(local + 28);
    if (at + csize > d.size()) { *err = "truncated entry " + e.name; return {}; }
    e.data.resize(usize);
    if (method == 0) {
      std::copy_n(&d[at], csize, e.data.begin());
    } else if (method == 8) {
      z_stream z{};
      if (inflateInit2(&z, -MAX_WBITS) != Z_OK) { *err = "inflate init"; return {}; }
      z.next_in = const_cast<Bytef*>(&d[at]);
      z.avail_in = csize;
      z.next_out = e.data.data();
      z.avail_out = usize;
      const int r = inflate(&z, Z_FINISH);
      inflateEnd(&z);
      if (r != Z_STREAM_END) { *err = "inflate failed on " + e.name; return {}; }
    } else {
      *err = "unsupported compression in " + e.name;
      return {};
    }
    out.push_back(std::move(e));
  }
  return out;
}

std::string Image(const fs::path& file, const fs::path& cache_dir, const std::vector<std::string>& exts,
                  std::string* err) {
  auto lower = [](std::string s) {
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
  };
  if (lower(file.extension().string()) != ".zip") return file.string();
  std::vector<Entry> all = ReadAll(file, err);
  // A zip of zips (TOSEC's Spectrum sets: "Game.TZX.zip", ...): an inner zip named <name><ext>.zip counts as <ext>,
  // its first file is taken out of it.
  for (Entry& e : std::vector<Entry>(all)) {
    const fs::path name = fs::path(e.name).filename();
    if (lower(name.extension().string()) != ".zip") continue;
    const fs::path tmp = cache_dir / ("inner_" + name.string());
    std::error_code ec;
    fs::create_directories(cache_dir, ec);
    { std::ofstream o(tmp, std::ios::binary); o.write(reinterpret_cast<const char*>(e.data.data()), std::streamsize(e.data.size())); }
    std::string inner_err;
    std::vector<Entry> inner = ReadAll(tmp, &inner_err);
    fs::remove(tmp, ec);
    if (inner.empty()) continue;
    inner[0].name = name.stem().string();   // "Game.TZX": its extension says what it is
    for (auto& x : all)
      if (x.name == e.name) x = std::move(inner[0]);
  }
  for (const std::string& ext : exts)
    for (Entry& e : all) {
      const fs::path name = fs::path(e.name).filename();
      if (lower(name.extension().string()) != ext) continue;
      std::error_code ec;
      fs::create_directories(cache_dir, ec);
      // a file with no extension (the C64 Gridrunner zip's "Gridrunner") is a program file
      const fs::path out = cache_dir / (ext.empty() ? name.string() + ".prg" : name.string());
      if (!fs::exists(out, ec) || fs::last_write_time(out, ec) < fs::last_write_time(file, ec) ||
          fs::file_size(out, ec) != e.data.size()) {
        std::ofstream o(out, std::ios::binary);
        o.write(reinterpret_cast<const char*>(e.data.data()), std::streamsize(e.data.size()));
        if (!o) { *err = "can't write " + out.string(); return {}; }
      }
      return out.string();
    }
  if (err->empty()) *err = file.string() + " has no game image in it";
  return {};
}

}  // namespace unzip
