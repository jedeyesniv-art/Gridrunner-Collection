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
  src/native/mx_view.cpp src/native/vr64_view.cpp)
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
target_link_libraries(retro8 PRIVATE common zlib_inflate m6502 resid opengl32 winmm)

# gridrunner.exe (GridrunnerCollection.exe in the play folder): the launcher - picks a game and starts its program
# (retro8.exe --game=<version>) or Steam.
add_executable(gridrunner WIN32 src/launcher.cpp src/launcher_view.cpp src/launcher_sound.cpp src/launcher_win.cpp
               src/games8.cpp)
target_link_libraries(gridrunner PRIVATE common winmm advapi32)
