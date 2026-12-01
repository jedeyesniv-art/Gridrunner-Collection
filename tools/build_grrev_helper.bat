@echo off
rem Builds the Gridrunner Revolution helper (src\grrev\d3d9_proxy.cpp; the Tempest Collection's Space Giraffe helper
rem made for it): 32-bit, as build\grrev\d3d9.dll. The launcher copies it next to GridRunnerRev_PC.exe (Steam 27810).
set "PATH=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer;%PATH%"
if exist "%ProgramFiles%\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars32.bat" (
  call "%ProgramFiles%\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars32.bat" >nul 2>&1
) else (
  call "%ProgramFiles(x86)%\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars32.bat" >nul 2>&1
)
set "SRC=%~dp0..\src\grrev"
set "OUT=%~dp0..\build\grrev"
if not exist "%OUT%" mkdir "%OUT%"
cl /nologo /O2 /MT /LD /EHsc /D_CRT_SECURE_NO_WARNINGS "%SRC%\d3d9_proxy.cpp" ^
   /Fo"%OUT%\d3d9.obj" /Fe"%OUT%\d3d9.dll" /link /DEF:"%SRC%\d3d9_proxy.def" user32.lib winmm.lib ole32.lib || exit /b 1
