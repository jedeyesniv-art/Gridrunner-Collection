Gridrunner Collection: these sources are copied from C:\Completed Projects\MinotaurArcade4K (the owner's mods, 2026-10-24)
and built by our CMake (targets ma_d3d11 / ma_opengl32 -> build\ma\); the launcher copies both DLLs next to
MinotaurArcade.exe before Steam starts the game (src/launcher.cpp kSteamHelpers). One change: d3d11\mod.cpp checks the
program's image size before reading the game's code at its fixed address (loaded into any other program it crashed).
Added (2026-12-01, owner): hide_cursor.h in both DLLs - the mouse pointer hidden over the game's window (GLFW30 /
OVRAppWindow, subclassed: WM_SETCURSOR over the picture sets none while the mouse has been still 2 s; moving it shows
it again). Log line "mouse pointer: hidden over the game".
The original notes follow; "this folder" = d3d11\, "glfix\" = opengl32\.

Minotaur Arcade Volume 1 - two mods
===================================
Steam offers two versions of the game: the DirectX 11 one (the default) and the OpenGL beta (Properties > Betas;
its readme is ReadmeBETA.rtf). Each mod is one DLL for one version:
  DirectX 11 version  ->  d3d11.dll      (this folder: 4K mode list, skip launcher, start fullscreen)
  OpenGL beta         ->  opengl32.dll   (glfix\: fixes text and graphics drawn as flat blocks of colour)
Switching versions in Steam leaves the DLLs in the game folder; the wrong one for a version does nothing harmful,
but only the matching one helps.

OpenGL beta graphics fix (glfix\)
---------------------------------
On current NVIDIA drivers the beta drew its text, title and tiles as flat coloured blocks. Two vertex shaders (the
tilemap instancing ones) read the palette with texture(sampler, uv, 0); the third argument of texture() is a bias,
which GLSL allows in fragment shaders only, and current drivers refuse to compile it ("error C5248: Use of 'bias'
argument in 'texture'"). The game then falls back to a shader without the palette. The comment in the shader says
tex2Dlod was meant: opengl32.dll rewrites those calls to textureLod() when - and only when - a shader fails to
compile with that error, and compiles it again. It forwards all 368 opengl32 exports; it wraps glShaderSource /
glCompileShader through wglGetProcAddress (how GLEW loads them). Log: %TEMP%\MinotaurArcadeGLFix.log.
It also keeps the beta at 60 frames a second at 120 Hz (the game steps once per frame, so it ran at double speed):
in a window it adds a compositor wait (DwmFlush) per frame - GLFW turns vsync into its own DwmFlush there; in
fullscreen, after each SwapBuffers, glFinish plus a vertical blank wait (D3DKMTWaitForVerticalBlankEvent; the
NVIDIA driver ignores swap intervals above 1). Owner confirmed the game speed is right. Note: the log's frame
count in fullscreen still read 120 a second at the last check - look there first if it ever seems fast again.
And it skips the beta's launcher (presses "Normal"; its screen mode and "Start FullScreen" box are remembered
by the launcher itself). Hold Shift until the launcher appears to get it as usual.
Install: copy glfix\opengl32.dll next to MinotaurArcade.exe. Uninstall: delete it. Rebuild: glfix\build.bat.
The beta lists 4K modes itself, and its launcher has a "Start FullScreen" box (both remembered).

DirectX 11 version - 4K launcher mod (d3d11.dll)
-----------------------------------------------

What it does (d3d11.dll in the game folder; the game itself is not modified):
  - The launcher lists every display mode. Unmodified, it only looks at the first 256 modes Windows reports,
    smallest first, so on a 4K TV the biggest it offered was 2048 x 1536 (4:3) - fullscreen ran at that and the
    TV stretched it to 16:9. The fix is one byte, changed in memory when the game starts, and only if the code is
    exactly the version it was made for (otherwise it leaves the game alone and says so in the log).
  - Skips the launcher: presses "Start Normal" with the mode you chose last time (3840 x 2160 @ 120 Hz).
  - Starts fullscreen (sends the game its own F1 key once; F1 still toggles as usual afterwards).

Hold Shift from starting the game until the launcher appears to get the launcher as usual (to change the
display mode, configure the keyboard, VR or Arcade mode). The mode you pick there is remembered.

Install:   copy d3d11.dll to C:\Program Files (x86)\Steam\steamapps\common\Minotaur Arcade Volume 1
Uninstall: delete that d3d11.dll
Log:       %TEMP%\MinotaurArcade4K.log
Rebuild:   build.bat (Visual Studio 2026 with its clang; mod.cpp + stubs.s forward all 51 d3d11 exports)

Steam's "verify files" and game updates leave the extra DLL alone. If an update changes the game's code, the
mode-list fix switches itself off (see the log) and needs redoing for the new version.

Notes: the launcher's mode-list loop is in the function at 0x1401017F0 (cmp r14d, 0x100 at RVA 0x101E10 ->
cmp r13d); the game's window procedure (0x140103310) toggles fullscreen on WM_KEYDOWN VK_F1. Don't hook the swap
chain's Present here: the Steam overlay hooks it the same way and the two recursed into a stack overflow.
The game restarts itself through Steam when started directly, so the DLL loads twice; only the second
process reaches the launcher.
