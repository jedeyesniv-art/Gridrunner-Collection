// dualsense_glfw.h - Gridrunner Collection, for both Minotaur Arcade mods (d3d11.dll, opengl32.dll): a PlayStation 5
// pad (DualSense, DualSense Edge) played without Steam Input (owner 2026-12-05: "Dualsense doesn't work here either
// ... we need the face buttons to act as expected").
// The game reads pads through GLFW 3.3's gamepad API (its own LoadLibrary / GetProcAddress of xinput1_4 for Xbox pads,
// DirectInput for the rest), and a DirectInput pad is a gamepad only if GLFW's built-in mapping list (SDL's
// gamecontrollerdb, strings in the exe) has its GUID: it has the DualShock 4 (054C:05C4 / 09CC / 0BA0) but no DualSense,
// so the DualSense was a plain joystick the game ignored. (An earlier try pointed the exe's own XInputGetState import
// at a DirectInput reader: the game never called it for a pad.)
// Ours: before the game's glfwInit reads that list (DllMain - our DLL is one of the exe's imports), two of its
// "platform:Mac OS X" PS4 entries (never used on Windows) are rewritten in place as Windows entries for the DualSense
// (030000004c050000e60c000000000000, PID 0CE6) and the Edge (PID 0DF2), each keeping the PS4 layout, which is the
// DualSense's DirectInput layout too (found for Gridrunner Revolution, NOTES.md): Cross a, Circle b, Square x,
// Triangle y, L1 / R1, L2 / R2 a3 / a4, Create back, Options start, PS guide, L3 / R3, hat = d-pad, sticks a0 a1 /
// a2 a5. Same length or shorter, NUL-ended. Both DLLs may load in one process: the second finds it done.
// (The collection's launcher keeps SDL from switching a Bluetooth DualSense to its enhanced reports, which
// DirectInput can't read.) Include once per DLL, after its Log(); call dualsense_glfw::Patch() from DllMain.
#pragma once

#include <windows.h>

#include <algorithm>
#include <cstring>

namespace dualsense_glfw {

// The exe's image sections, searched for a NUL-terminated string starting with `text`; nullptr if absent.
static char* Find(const char* text) {
  auto* base = reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
  auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
  const size_t n = std::strlen(text);
  IMAGE_SECTION_HEADER* sec = IMAGE_FIRST_SECTION(nt);
  for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++sec) {
    if (!(sec->Characteristics & IMAGE_SCN_MEM_READ) || (sec->Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
    const size_t size = (std::min)(sec->Misc.VirtualSize, sec->SizeOfRawData);
    char* p = reinterpret_cast<char*>(base + sec->VirtualAddress);
    char* end = p + size;
    while (p + n <= end) {
      char* hit = static_cast<char*>(std::memchr(p, text[0], end - p - n + 1));
      if (!hit) break;
      if (std::memcmp(hit, text, n) == 0 && (hit == reinterpret_cast<char*>(base + sec->VirtualAddress) || hit[-1] == 0))
        return hit;
      p = hit + 1;
    }
  }
  return nullptr;
}

// One Mac entry of `from_pid` (4 hex digits, little-endian as in the GUID) rewritten for `to_pid`.
static void Rewrite(const char* from_pid, const char* to_pid, const char* name) {
  char want[64];
  std::strcpy(want, "030000004c050000");
  std::strcat(want, to_pid);
  std::strcat(want, "000000000000,");
  if (Find(want)) return Log("PlayStation 5 pads: %s mapping already there", name);
  char from[64];
  std::strcpy(from, "030000004c050000");
  std::strcat(from, from_pid);
  std::strcat(from, "000000010000,PS4 Controller,");
  char* entry = Find(from);
  static const char kMac[] = "platform:Mac OS X,";
  const size_t len = entry ? std::strlen(entry) : 0;
  if (!entry || len < sizeof kMac || std::strcmp(entry + len - (sizeof kMac - 1), kMac) != 0)
    return Log("PlayStation 5 pads: no PS4 entry to make the %s's (a different game version?) - left alone", name);
  // GUID, the PS4 mapping between the name and the platform, then platform:Windows,
  char out[512];
  const char* mapping = entry + std::strlen(from);
  const size_t mapping_len = len - std::strlen(from) - (sizeof kMac - 1);
  if (std::strlen(want) + std::strlen(name) + 1 + mapping_len + 17 + 1 > (std::min)(sizeof out, len + 1)) return;
  std::strcpy(out, want);
  std::strcat(out, name);
  std::strcat(out, ",");
  std::strncat(out, mapping, mapping_len);
  std::strcat(out, "platform:Windows,");
  DWORD old = 0;
  if (!VirtualProtect(entry, len + 1, PAGE_READWRITE, &old)) return Log("PlayStation 5 pads: can't write the list");
  std::memcpy(entry, out, std::strlen(out) + 1);
  VirtualProtect(entry, len + 1, old, &old);
  Log("PlayStation 5 pads: %s mapped as a gamepad (%s)", name, out);
}

static void Patch() {
  Rewrite("a00b", "e60c", "PS5 Controller");
  Rewrite("cc09", "f20d", "DualSense Edge");
}

}  // namespace dualsense_glfw
