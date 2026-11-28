// unzip.h - reads the game images we are given as zips (the cores can't all open them: Atari800's zip support fails).
#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace unzip {

struct Entry { std::string name; std::vector<uint8_t> data; };

// Every file in the zip (stored or deflated); empty on error (err says why).
std::vector<Entry> ReadAll(const std::filesystem::path& zip, std::string* err);

// The image to hand a core: a zip's first file with one of the extensions (".prg", ...; case ignored; "" = a file
// with none, written as .prg) written to
// cache_dir (kept between runs; rewritten when the zip is newer); a file that isn't a zip as it is. "" on error.
std::string Image(const std::filesystem::path& file, const std::filesystem::path& cache_dir,
                  const std::vector<std::string>& exts, std::string* err);

}  // namespace unzip
