// launcher_win.h - Windows / Steam helpers for the launcher (from the Tempest Collection's launcher.cpp).
#pragma once
#define NOMINMAX
#include <windows.h>

#include <filesystem>
#include <string>
#include <vector>

namespace lwin {

HANDLE FindProcess(const wchar_t* exe);                 // a running process by program name (SYNCHRONIZE), or nullptr
std::string ReadFile(const std::filesystem::path& p);
std::string VdfValue(const std::string& s, const std::string& key, size_t from = 0);
bool UnderWine();                                       // Proton (the Steam Deck); LAUNCHER_FAKE_WINE=1 for tests
bool LinuxProcessRunning(const wchar_t* exe);           // under Proton: Linux's process list (Z:\proc)
std::filesystem::path HostPath(std::string p);
std::vector<std::filesystem::path> SteamRoots();
std::filesystem::path SteamGameDir(const char* app);    // installed Steam game's folder, or empty
std::filesystem::path SteamExePath();
bool RunDetached(const std::filesystem::path& exe, const std::wstring& args);
HWND FindProcessWindow(DWORD pid);
HWND FindGameWindow(DWORD pid);
bool CoversMonitor(HWND w);       // fullscreen: the window fills its monitor   // its main window: the one in front if it is the process's, else the largest
bool ForceForeground(HWND me);
bool CopyIfDifferent(const std::filesystem::path& src, const std::filesystem::path& dst);
std::string SteamLaunchOptions(const char* app);   // the player's launch options for app; "?" = Steam's unreadable
bool SuspendProcess(HANDLE process);   // every thread frozen (ntdll NtSuspendProcess)
bool ResumeProcess(HANDLE process);
// The screen under window w (BGRA, top down, its size).
bool CaptureWindow(HWND w, std::vector<uint32_t>* px, int* width, int* height);

}  // namespace lwin
