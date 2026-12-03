# Builds and refreshes the owner's Gridrunner Collection play folder: C:\JohnGames\GridrunnerCollection (the owner's
# own copy, for their own devices - it holds the games: never publish it). The owner copies it to the Steam Deck.
#
#   GridrunnerCollection.exe   the launcher (build\gridrunner.exe)
#   retro8.exe                 the 8-bit versions (emulated + our native remasters)
#   sgr.exe                    Super Gridrunner (Atari ST)
#   cores\                     the libretro cores retro8 runs (VICE x64sc / xvic / xplus4, Atari800)
#   system\                    the cores' own files (VICE)
#   roms\                      the C64 / VIC-20 ROMs our native machines boot
#   grpp\                      Frogacuda's Gridrunner++ Enhanced Edition (with its licences)
#   grios\                     Gridrunner iOS (Minotaur Project Remastered's touchHLE exe; writes its saves beside it)
#   ma\  grrev\                the Steam helpers the launcher copies next to Gridrunner 2018 / Gridrunner Revolution
#   art\                       the launcher's covers and MORE LLAMASOFT pictures
#   steam_art\                 the Steam library art the launcher's Y (add to Steam) uses (tools\steam_art.py)
#   game\                      the game images (hard links to the repo's: no second copy on this disk)
#   userdata\                  settings, saves and save states - the play folder's OWN, never overwritten: only files
#                              it lacks come from build\userdata (settings ones start fullscreen)
#   README.txt                 Steam Deck steps
#
# Usage: powershell -ExecutionPolicy Bypass -File tools\package_collection.ps1 [-SkipBuild] [-Dest <folder>]
param([switch]$SkipBuild, [string]$Dest = "C:\JohnGames\GridrunnerCollection")

$ErrorActionPreference = "Stop"
$repo = Split-Path -Parent $PSScriptRoot
$build = Join-Path $repo "build"
$dist = $Dest

if (-not $SkipBuild) {
    $log = Join-Path $build "package_build.log"
    cmd /c "`"$repo\build.bat`" > `"$log`" 2>&1"
    if ($LASTEXITCODE -ne 0 -or (Select-String -Path $log -Pattern "FAILED|error:" -CaseSensitive -Quiet)) {
        Write-Error "build failed: see $log"
    }
}
foreach ($f in @("gridrunner.exe", "retro8.exe", "sgr.exe", "grpp\grpp_enhanced.exe", "grios\Gridrunner.exe",
                 "ma\d3d11.dll", "ma\opengl32.dll", "grrev\d3d9.dll", "roms\c64", "roms\vic20", "system")) {
    if (-not (Test-Path (Join-Path $build $f))) { Write-Error "build\$f missing (build.bat, tools\get_grios.sh)" }
}

# userdata is set aside and put back; everything else is made afresh. If a run stopped between the two, the set-aside
# copy is still in build\ and is used.
$kept = Join-Path $build "userdata_play_kept"
$distUd = Join-Path $dist "userdata"
if (Test-Path $distUd) {
    if (Test-Path $kept) { Remove-Item -Recurse -Force $kept }
    Move-Item $distUd $kept
}
if (Test-Path $dist) { Remove-Item -Recurse -Force $dist }
foreach ($d in @("", "game", "cores", "art", "ma", "grrev", "grios")) {
    New-Item -ItemType Directory -Force (Join-Path $dist $d) | Out-Null
}

# Programs, cores and their files.
Copy-Item (Join-Path $build "gridrunner.exe") (Join-Path $dist "GridrunnerCollection.exe")
Copy-Item (Join-Path $build "retro8.exe") $dist
Copy-Item (Join-Path $build "sgr.exe") $dist
Copy-Item (Join-Path $build "cores\*.dll") (Join-Path $dist "cores") -Exclude "fuse_libretro.dll"   # (Voidrunner ZX: removed)
Copy-Item -Recurse (Join-Path $build "system") (Join-Path $dist "system")
Copy-Item -Recurse (Join-Path $build "roms") (Join-Path $dist "roms")
Copy-Item -Recurse (Join-Path $build "grpp") (Join-Path $dist "grpp")
# Gridrunner iOS: the exe only (it writes its options, log and saves beside itself on first start)
Copy-Item (Join-Path $build "grios\Gridrunner.exe") (Join-Path $dist "grios")
Copy-Item (Join-Path $build "ma\d3d11.dll"), (Join-Path $build "ma\opengl32.dll") (Join-Path $dist "ma")
Copy-Item (Join-Path $build "grrev\d3d9.dll") (Join-Path $dist "grrev")

# The launcher's art: covers (tools\make_covers.py) + MORE LLAMASOFT (tools\more_art.py).
Get-ChildItem (Join-Path $repo "art\panels") -Filter "*.png" | Copy-Item -Destination (Join-Path $dist "art")
# Steam library art for the launcher's "add to Steam" (tools\steam_art.py -> art\steam\, not in git).
$steamart = Join-Path $repo "art\steam"
if (-not (Test-Path $steamart)) { & python -I (Join-Path $repo "tools\steam_art.py") | Out-Null }
if (Test-Path $steamart) {
    New-Item -ItemType Directory -Force (Join-Path $dist "steam_art") | Out-Null
    Get-ChildItem $steamart -Filter "*.png" | Where-Object { $_.Name -ne "preview_title.png" } |
        Copy-Item -Destination (Join-Path $dist "steam_art")
} else {
    Write-Warning "no art\steam (run tools\steam_art.py): no Steam library art in the package"
}

# The games (hard links: same disk, no second copy; copying the folder elsewhere copies them).
$games = @("gridrunner-c64.zip", "gridrunner-c64.prg", "gridrunner-vic20-cart.prg", "gridrunner-atari8.zip",
           "matrix-c64.prg", "matrix-vic20.zip", "matrix-c16.zip", "voidrunner-c16.zip", "Voidrunner_C64_EN.zip",
           "Llamatron ST.msa", "super-gridrunner-amiga.zip")
foreach ($g in $games) {
    $src = Join-Path $repo $g
    if (-not (Test-Path -LiteralPath $src)) { Write-Warning "missing: $g"; continue }
    New-Item -ItemType HardLink -Path (Join-Path $dist "game\$g") -Target $src | Out-Null
}

# userdata: the play folder's own (kept above); then any file it lacks from build\userdata (settings, states, saves) -
# not the unpacked-zip cache, logs or *.bak. Settings files copied from build\ start fullscreen.
if (Test-Path $kept) {
    Move-Item $kept $distUd
    Write-Host "userdata: the play folder's own kept (files it lacks added from build\userdata)"
} else {
    New-Item -ItemType Directory -Force $distUd | Out-Null
}
$srcUd = Join-Path $build "userdata"
if (Test-Path $srcUd) {
    $srcUd = (Resolve-Path $srcUd).Path
    Get-ChildItem $srcUd -Recurse -File | Where-Object {
        $rel = $_.FullName.Substring($srcUd.Length + 1)
        $_.Name -notlike "*.bak" -and -not ($rel -like "cache\*") -and -not ($rel -like "logs\*")
    } | ForEach-Object {
        $dst = Join-Path $distUd $_.FullName.Substring($srcUd.Length + 1)
        if (-not (Test-Path -LiteralPath $dst)) {
            New-Item -ItemType Directory -Force (Split-Path $dst) | Out-Null
            Copy-Item -LiteralPath $_.FullName $dst
            if ($_.Name -like "*settings.txt") {
                $t = (Get-Content -LiteralPath $dst) -replace '^fullscreen\s*=.*$', 'fullscreen = 1'
                Set-Content -Encoding ascii -LiteralPath $dst $t
            }
        }
    }
}

@"
GRIDRUNNER COLLECTION
=====================
Run GridrunnerCollection.exe. LEFT / RIGHT picks a game; UP / DOWN picks its version (VIC-20 / C16, C64, Atari);
A starts it. The 8-bit games' menus have an ENHANCED section: Enhanced mode off plays the original as it was.
Each game runs fullscreen and comes back to the launcher when you quit. Back (View) opens the game's menu (settings, save states, quit to the launcher) - in every game here,
also the Steam ones and Gridrunner++ / iOS (the game pauses under it).

  GRIDRUNNER / MATRIX / VOIDRUNNER   retro8.exe (C64, VIC-20, C16, Atari 8-bit)   game\
  SUPER GRIDRUNNER (Atari ST)        sgr.exe                                                  game\Llamatron ST.msa
  SUPER GRIDRUNNER (Amiga)           sgr.exe --amiga (UP / DOWN on its panel)          game\super-gridrunner-amiga.zip
  GRIDRUNNER++                       grpp\ (Frogacuda's Enhanced Edition; UP / DOWN: Arse on Fire)
  GRIDRUNNER iOS                     grios\Gridrunner.exe (touchHLE; its saves beside it)
  GRIDRUNNER REVOLUTION              your Steam copy; the launcher puts grrev\d3d9.dll next to it
                                     (borderless, 60 fps, B backs out of menus, the visualiser hears the music)
  GRIDRUNNER 2018                    your Steam copy (Minotaur Arcade Volume 1); the launcher puts ma\d3d11.dll and
                                     ma\opengl32.dll next to it (display modes, graphics fix, no mouse pointer)

Settings, saves and save states live in userdata\. This folder is a private copy: do not share it.

STEAM DECK (desktop mode, then play in game mode):
 1. Copy this whole folder to the Deck, e.g. /home/deck/Games/GridrunnerCollection
    (when updating: copy over the old one - keep the Deck's userdata\ if you want its saves and settings).
 2. Steam (desktop mode) > Games > Add a Non-Steam Game > Browse > pick GridrunnerCollection.exe
    (set the file type filter to All Files to see .exe files).
 3. In the new entry: Properties > Compatibility > Force the use of a specific Steam Play compatibility tool
    > Proton Experimental (or the newest Proton).
 4. The Steam games need Proton to load our helpers instead of its own DLLs - set once in Steam, each game's
    Properties > General > Launch options (the launcher says "setup needed" on its panel until it's there):
      Minotaur Arcade Volume 1 (Gridrunner 2018):  WINEDLLOVERRIDES="d3d11,opengl32=n,b" %command%
      Gridrunner Revolution:                      WINEDLLOVERRIDES="d3d9=n,b" %command%
 5. Back in game mode, launch it from your library.
"@ | Set-Content -Encoding ascii (Join-Path $dist "README.txt")

$size = (Get-ChildItem $dist -Recurse -File | Measure-Object Length -Sum).Sum / 1MB
Write-Host ("play folder: {0} ({1:N0} MB)" -f $dist, $size)
