@echo off
rem Builds Gridrunner++ (Frogacuda's Gridrunner++ Enhanced Edition: third_party\grpp, fetched and patched by
rem tools\get_third_party.sh) with our SDL: build\grpp_build\grpp_enhanced.exe + SDL3.dll.
rem Release, clang, Ninja, inside the VS x64 environment (as build.bat). Paths with forward slashes: SDL's CMake
rem chokes on backslashes in SDL3_SOURCE_DIR.
set "PATH=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer;%PATH%"
call "%ProgramFiles%\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
set "PATH=%ProgramFiles%\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin;%PATH%"
for %%I in ("%~dp0..") do set "ROOT=%%~fI"
set "ROOT=%ROOT:\=/%"
if not exist "%ROOT%/build/grpp_build/build.ninja" cmake -S "%ROOT%/third_party/grpp" -B "%ROOT%/build/grpp_build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ "-DSDL3_SOURCE_DIR=%ROOT%/third_party/SDL" -DBUILD_TESTING=OFF || exit /b 1
cmake --build "%ROOT%/build/grpp_build" --target grpp_app %* || exit /b 1
rem The play layout: build\grpp\ = grpp_enhanced.exe + SDL3.dll + assets\ + its licence files (the launcher starts
rem grpp\grpp_enhanced.exe next to it).
set "OUT=%ROOT%/build/grpp"
cmake -E make_directory "%OUT%" || exit /b 1
cmake -E copy_if_different "%ROOT%/build/grpp_build/grpp_enhanced.exe" "%ROOT%/build/grpp_build/SDL3.dll" "%ROOT%/third_party/grpp/LICENSE.txt" "%ROOT%/third_party/grpp/THIRD-PARTY-NOTICES.txt" "%OUT%" || exit /b 1
rem Our res\utf8.manifest merged into its manifest (UTF-8 code page: paths with accents in them - the game folder,
rem the user name in its saves' %APPDATA% folder - work; see the file).
mt.exe -nologo -inputresource:"%OUT%/grpp_enhanced.exe";#1 -manifest "%ROOT%/res/utf8.manifest" -outputresource:"%OUT%/grpp_enhanced.exe";#1 || exit /b 1
cmake -E copy_directory "%ROOT%/third_party/grpp/assets" "%OUT%/assets" || exit /b 1
cmake -E copy_directory "%ROOT%/third_party/grpp/LICENSES" "%OUT%/LICENSES" || exit /b 1
