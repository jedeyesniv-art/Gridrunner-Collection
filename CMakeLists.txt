cmake_minimum_required(VERSION 3.24)
project(GridrunnerCollection VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# SDL3, static (3.4.16, as in the other collections).
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
add_subdirectory("${CMAKE_SOURCE_DIR}/third_party/SDL" "${CMAKE_BINARY_DIR}/sdl" EXCLUDE_FROM_ALL)

# res/utf8.manifest (in each program's sources, merged into its manifest by the linker): the programs' narrow code
# page is UTF-8 - paths with accents or non-Latin letters in them work (see the file).

# The shared pieces every game program uses (from the Tempest Collection).
add_library(common STATIC src/menu.cpp src/pixfont.cpp src/controls.cpp src/pads.cpp src/settings.cpp src/volume.cpp
            src/runlog.cpp src/crt.cpp src/crt_menu.cpp)
target_include_directories(common PUBLIC src)
target_link_libraries(common PUBLIC SDL3::SDL3-static)
target_compile_definitions(common PUBLIC _CRT_SECURE_NO_WARNINGS _USE_MATH_DEFINES)

# The native 8-bit ports: our 6502 core (src/native) and its test (Klaus Dormann's functional test, fetched to logs\).
add_library(m6502 STATIC src/native/m6502.cpp)
target_include_directories(m6502 PUBLIC src/native)
# reSID (GPL-2, from VICE 3.10: third_party/resid, unmodified) - the SID for the native C64 ports
# (the classic filter.cc; filter8580new.cc is VICE's alternative for the 8580 - one or the other)
file(GLOB RESID_SRC third_party/resid/*.cc)
list(FILTER RESID_SRC EXCLUDE REGEX "filter8580new")
add_library(resid STATIC ${RESID_SRC})
target_include_directories(resid PUBLIC third_party/resid)
target_compile_options(resid PRIVATE -w)
add_executable(m6502_test tests/m6502_test.cpp)
target_link_libraries(m6502_test PRIVATE m6502)

# retro8.exe: the 8-bit versions through the VICE / Atari800 libretro cores (DLLs in build\cores\, built with
# tools/build_cores.sh).
add_library(zlib_inflate STATIC third_party/zlib/adler32.c third_party/zlib/crc32.c third_party/zlib/inffast.c
            third_party/zlib/inflate.c third_party/zlib/inftrees.c third_party/zlib/zutil.c)
target_include_directories(zlib_inflate PUBLIC third_party/zlib)
target_compile_options(zlib_inflate PRIVATE -w)
add_executable(retro8 WIN32 src/retro8_main.cpp src/games8.cpp src/stick.cpp src/lr_host.cpp src/unzip.cpp src/native/c64lite.cpp
  src/native/gr64_view.cpp src/native/vic20lite.cpp src/native/vicsound.cpp src/native/gr20_view.cpp
  src/native/mx_view.cpp src/native/vr64_view.cpp src/native/c16lite.cpp src/native/vr16_view.cpp
  src/native/atarilite.cpp src/native/gra8_view.cpp res/utf8.manifest)
# atarilite's OS ROM: AltirraOS XL (Avery Lee, permissive licence) as atari800 carries it, compiled in.
add_library(altirraos STATIC third_party/atari800/atari800/src/roms/altirraos_xl.c)
target_include_directories(altirraos PRIVATE src/native/a8os)
# vic20lite runs the VIC-20's own ROMs: VICE's copies (fetched with vice-libretro), next to the program in roms/vic20.
file(COPY third_party/vice-libretro/vice/data/VIC20/kernal.901486-06.bin
          third_party/vice-libretro/vice/data/VIC20/kernal.901486-07.bin
          third_party/vice-libretro/vice/data/VIC20/basic-901486-01.bin
          third_party/vice-libretro/vice/data/VIC20/chargen-901460-03.bin
     DESTINATION ${CMAKE_BINARY_DIR}/roms/vic20)
# c64lite too (the C64's ROMs - KERNAL 901227-03 as VICE's C64 models): roms/c64.
file(COPY third_party/vice-libretro/vice/data/C64/kernal-901227-03.bin
          third_party/vice-libretro/vice/data/C64/basic-901226-01.bin
          third_party/vice-libretro/vice/data/C64/chargen-901225-01.bin
     DESTINATION ${CMAKE_BINARY_DIR}/roms/c64)
# c16lite (the C16's ROMs - KERNAL 318004-05 PAL / 318005-05 NTSC, BASIC 318006-01 as VICE's C16 models): roms/c16.
file(COPY third_party/vice-libretro/vice/data/PLUS4/kernal-318004-05.bin
          third_party/vice-libretro/vice/data/PLUS4/kernal-318005-05.bin
          third_party/vice-libretro/vice/data/PLUS4/basic-318006-01.bin
     DESTINATION ${CMAKE_BINARY_DIR}/roms/c16)
target_link_libraries(retro8 PRIVATE common zlib_inflate m6502 resid altirraos opengl32 winmm)

# gridrunner.exe (GridrunnerCollection.exe in the play folder): the launcher - picks a game and starts its program
# (retro8.exe --game=<version>) or Steam.
add_executable(gridrunner WIN32 src/launcher.cpp src/launcher_view.cpp src/launcher_sound.cpp src/launcher_win.cpp
               src/games8.cpp src/steam_shortcut.cpp res/gridrunner.rc res/utf8.manifest)
target_link_libraries(gridrunner PRIVATE common winmm advapi32)
# sgr.exe: Super Gridrunner (Atari ST) - the 68000 program on Musashi (third_party/musashi, MIT-style; fetched by
# tools/get_third_party.sh) in Llamasoft on the Atari's ST machine (src/sgr, from C:\LlamatronRecomp: its Super
# Gridrunner parts only). Musashi's sources are copied to the build folder with our m68kconf.h over theirs, and its
# opcode tables generated by its m68kmake tool (as Llamasoft on the Atari builds it).
set(MUSASHI_SRC ${CMAKE_SOURCE_DIR}/third_party/musashi)
set(MUSASHI_GEN ${CMAKE_BINARY_DIR}/musashi)
file(MAKE_DIRECTORY ${MUSASHI_GEN})
foreach(f m68k.h m68kcpu.h m68kcpu.c m68kdasm.c m68kfpu.c m68kmmu.h m68k_in.c m68kmake.c)
  configure_file(${MUSASHI_SRC}/${f} ${MUSASHI_GEN}/${f} COPYONLY)
endforeach()
file(COPY ${MUSASHI_SRC}/softfloat DESTINATION ${MUSASHI_GEN})
configure_file(${CMAKE_SOURCE_DIR}/src/sgr/musashi/m68kconf.h ${MUSASHI_GEN}/m68kconf.h COPYONLY)
add_executable(m68kmake ${MUSASHI_GEN}/m68kmake.c)
target_compile_definitions(m68kmake PRIVATE _CRT_SECURE_NO_WARNINGS)
add_custom_command(
  OUTPUT ${MUSASHI_GEN}/m68kops.c ${MUSASHI_GEN}/m68kops.h
  COMMAND m68kmake ${MUSASHI_GEN} ${MUSASHI_GEN}/m68k_in.c
  DEPENDS m68kmake ${MUSASHI_GEN}/m68k_in.c
  WORKING_DIRECTORY ${MUSASHI_GEN})
add_library(musashi STATIC ${MUSASHI_GEN}/m68kcpu.c ${MUSASHI_GEN}/m68kdasm.c ${MUSASHI_GEN}/m68kops.c
            ${MUSASHI_GEN}/softfloat/softfloat.c src/sgr/musashi_state.c)
target_include_directories(musashi PUBLIC ${MUSASHI_GEN})
target_compile_definitions(musashi PRIVATE _CRT_SECURE_NO_WARNINGS)
target_compile_options(musashi PRIVATE -w)
add_executable(sgr WIN32 src/sgr/sgr_main.cpp src/sgr/machine.cpp src/sgr/cpu_musashi.cpp src/sgr/ym2149.cpp
               src/sgr/disk.cpp src/sgr/savestate.cpp src/sgr/log.cpp src/sgr/crash.cpp src/sgr/gridrunner.cpp
               src/sgr/remaster.cpp src/sgr/remaster_grid.cpp src/sgr/rumble.cpp src/sgr/sgr_pad.cpp
               src/sgr/amiga.cpp src/unzip.cpp res/utf8.manifest)
target_include_directories(sgr PRIVATE src/sgr)
target_link_libraries(sgr PRIVATE common musashi zlib_inflate dbghelp winmm)
# The Amiga machine (src/sgr/amiga.*), headless test driver.
add_executable(amiga_test src/sgr/amiga_test.cpp src/sgr/amiga.cpp src/sgr/cpu_musashi.cpp src/unzip.cpp)
target_include_directories(amiga_test PRIVATE src/sgr src)
target_link_libraries(amiga_test PRIVATE musashi zlib_inflate)
# Minotaur Arcade Volume 1 (Gridrunner 2018, Steam): the owner's two fixes, copied next to MinotaurArcade.exe by the
# launcher before Steam starts it (as the Tempest Collection's Steam helpers). Sources from C:\Completed
# Projects\MinotaurArcade4K (src/ma/README.txt): d3d11.dll (DirectX 11 version: every display mode listed - 4K -, the
# launcher skipped, fullscreen) and opengl32.dll (the OpenGL beta: its shaders fixed, 60 fps at 120 Hz). Each forwards
# every export of the real DLL (stubs.s + the .def). Out: build\ma\.
enable_language(ASM)
foreach(ma d3d11 opengl32)
  add_library(ma_${ma} SHARED src/ma/${ma}/stubs.s src/ma/${ma}/${ma}.def)
  set_target_properties(ma_${ma} PROPERTIES OUTPUT_NAME ${ma} RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/ma
                        PREFIX "")
  target_compile_definitions(ma_${ma} PRIVATE _CRT_SECURE_NO_WARNINGS)
endforeach()
target_sources(ma_d3d11 PRIVATE src/ma/d3d11/mod.cpp)
target_link_libraries(ma_d3d11 PRIVATE user32 dxgi)
target_sources(ma_opengl32 PRIVATE src/ma/opengl32/glfix.cpp)
target_link_libraries(ma_opengl32 PRIVATE user32 gdi32 dwmapi)
