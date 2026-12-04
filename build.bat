@echo off
rem Builds the Gridrunner Collection into build\ (Release, clang, Ninja) inside the VS x64 environment.
set "PATH=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer;%PATH%"
call "%ProgramFiles%\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
set "PATH=%ProgramFiles%\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin;%PATH%"
if not exist "%~dp0build\build.ninja" cmake -S "%~dp0." -B "%~dp0build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ || exit /b 1
cmake --build "%~dp0build" %* || exit /b 1
rem Gridrunner++ (Frogacuda's source, once fetched by tools\get_third_party.sh): build\grpp\
if exist "%~dp0third_party\grpp\CMakeLists.txt" call "%~dp0tools\build_grpp.bat" || exit /b 1
rem Gridrunner Revolution's helper (32-bit d3d9.dll, src\grrev): build\grrev\
call "%~dp0tools\build_grrev_helper.bat" >nul || exit /b 1
