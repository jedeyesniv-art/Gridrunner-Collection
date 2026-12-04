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
# -Release: the PUBLIC package instead - dist\release\GridrunnerCollection\ + dist\GridrunnerCollection-<date>.zip:
#   no games (game\ says what goes there) except Gridrunner iOS (its exe with the IPA built in: the owner has
#   permission to distribute it, as in the earlier collections), an empty userdata\ (each program writes its defaults on first start), licences\ with the licence texts and where
#   the source is. Ends with a check that refuses game or owner files.
#
# Usage: powershell -ExecutionPolicy Bypass -File tools\package_collection.ps1 [-SkipBuild] [-Dest <folder>] [-Release]
param([switch]$SkipBuild, [string]$Dest = "C:\JohnGames\GridrunnerCollection", [switch]$Release)

$ErrorActionPreference = "Stop"
$repo = Split-Path -Parent $PSScriptRoot
$build = Join-Path $repo "build"
$dist = if ($Release) { Join-Path $repo "dist\release\GridrunnerCollection" } else { $Dest }

if (-not $SkipBuild) {
    $log = Join-Path $build "package_build.log"
    cmd /c "`"$repo\build.bat`" > `"$log`" 2>&1"
    if ($LASTEXITCODE -ne 0 -or (Select-String -Path $log -Pattern "FAILED|error:" -CaseSensitive -Quiet)) {
        Write-Error "build failed: see $log"
    }
}
$needed = @("gridrunner.exe", "retro8.exe", "sgr.exe", "grpp\grpp_enhanced.exe", "grios\Gridrunner.exe", "ma\d3d11.dll",
            "ma\opengl32.dll", "grrev\d3d9.dll", "roms\c64", "roms\vic20", "roms\c16", "system")
foreach ($f in $needed) {
    if (-not (Test-Path (Join-Path $build $f))) { Write-Error "build\$f missing (build.bat, tools\get_grios.sh)" }
}

# userdata is set aside and put back; everything else is made afresh. If a run stopped between the two, the set-aside
# copy is still in build\ and is used.
$kept = Join-Path $build "userdata_play_kept"
$distUd = Join-Path $dist "userdata"
if (-not $Release -and (Test-Path $distUd)) {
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
Copy-Item (Join-Path $build "cores\*.dll") (Join-Path $dist "cores") -Exclude "fuse_libretro.dll", "puae_libretro.dll"
# (not packaged: fuse - Voidrunner ZX, removed; puae - only the reference for our own Amiga: build\ keeps it)
Copy-Item -Recurse (Join-Path $build "system") (Join-Path $dist "system")
Copy-Item -Recurse (Join-Path $build "roms") (Join-Path $dist "roms")
Copy-Item -Recurse (Join-Path $build "grpp") (Join-Path $dist "grpp")
# Gridrunner iOS: the exe only (it writes its options, log and saves beside itself on first start). In a release too:
# the owner has permission to distribute it with the IPA.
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

# The launcher's sounds (tools\launcher_sounds.py -> art\sounds\, not in git: Gridrunner iOS's shot and power-up
# collect - shipped with the iOS game, as it is).
$sounds = Join-Path $repo "art\sounds"
if (-not (Test-Path (Join-Path $sounds "move.wav"))) { & python -I (Join-Path $repo "tools\launcher_sounds.py") | Out-Null }
if (Test-Path (Join-Path $sounds "move.wav")) {
    New-Item -ItemType Directory -Force (Join-Path $dist "sounds") | Out-Null
    Get-ChildItem $sounds -Filter "*.wav" | Copy-Item -Destination (Join-Path $dist "sounds")
} else {
    Write-Warning "no art\sounds (run tools\launcher_sounds.py with the Gridrunner IPA): the launcher is silent"
}

# The games (hard links: same disk, no second copy; copying the folder elsewhere copies them).
$games = @("gridrunner-c64.zip", "gridrunner-c64.prg", "gridrunner-vic20-cart.prg", "gridrunner-atari8.zip",
           "matrix-c64.prg", "matrix-vic20.zip", "matrix-c16.zip", "voidrunner-c16.zip", "Voidrunner_C64_EN.zip",
           "Llamatron ST.msa", "super-gridrunner-amiga.zip")
if ($Release) {
@"
NO GAMES ARE INCLUDED: put your own copies here, with these names (the launcher greys out a version until its file
is here and says what it is looking for):

  gridrunner-vic20-cart.prg     Gridrunner, VIC-20 (the HES cartridge, `$A000)
  gridrunner-c64.prg            Gridrunner, C64 (the original program - mwenge/gridrunner's orig/gridrunner.prg)
  gridrunner-atari8.zip         Gridrunner, Atari 8-bit (a zip holding the .atr disk)
  matrix-vic20.zip              Matrix, VIC-20 (a zip holding the program)
  matrix-c64.prg                Matrix, C64 (the original program - mwenge/matrix's orig/matrix.prg)
  matrix-c16.zip                Matrix, C16 / Plus/4 (a zip holding the program)
  voidrunner-c16.zip            Voidrunner, C16 (a zip holding the program)
  Voidrunner_C64_EN.zip         Voidrunner, C64 (a zip holding the tape)
  Llamatron ST.msa              Super Gridrunner, Atari ST (it is on the Llamatron disk)
  super-gridrunner-amiga.zip    Super Gridrunner, Amiga (a zip holding the .adf, or the .adf itself)
"@ | Set-Content -Encoding ascii (Join-Path $dist "game\PUT YOUR GAMES HERE.txt")
$games = @()
}
foreach ($g in $games) {
    $src = Join-Path $repo $g
    if (-not (Test-Path -LiteralPath $src)) { Write-Warning "missing: $g"; continue }
    New-Item -ItemType HardLink -Path (Join-Path $dist "game\$g") -Target $src | Out-Null
}

# userdata: the play folder's own (kept above); then any file it lacks from build\userdata (settings, states, saves) -
# not the unpacked-zip cache, logs or *.bak. Settings files copied from build\ start fullscreen.
if ($Release) {
    New-Item -ItemType Directory -Force $distUd | Out-Null
} elseif (Test-Path $kept) {
    Move-Item $kept $distUd
    Write-Host "userdata: the play folder's own kept (files it lacks added from build\userdata)"
} else {
    New-Item -ItemType Directory -Force $distUd | Out-Null
}
$srcUd = Join-Path $build "userdata"
if (-not $Release -and (Test-Path $srcUd)) {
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

# Licences: the notices (licences\THIRD-PARTY-NOTICES.txt in the repo), each licence text, and where the source is.
$lic = Join-Path $dist "licences"
New-Item -ItemType Directory -Force $lic | Out-Null
Copy-Item (Join-Path $repo "LICENSE") (Join-Path $lic "Gridrunner Collection - LICENSE.txt")
Copy-Item (Join-Path $repo "licences\THIRD-PARTY-NOTICES.txt") $lic
$tp = Join-Path $repo "third_party"
$texts = @(
    @("reSID - COPYING.txt", "resid\COPYING"),
    @("VICE - COPYING.txt", "vice-libretro\COPYING"),
    @("Atari800 - COPYING.txt", "atari800\atari800\COPYING"),
    @("SDL 3 - LICENSE.txt", "SDL\LICENSE.txt"),
    @("touchHLE - LICENSE (MPL-2.0).txt", "touchhle\LICENSE")
)
foreach ($t in $texts) {
    $from = Join-Path $tp $t[1]
    if (-not (Test-Path $from)) { Write-Error "third_party\$($t[1]) missing (tools/get_third_party.sh)" }
    Copy-Item $from (Join-Path $lic $t[0])
}
foreach ($core in @("vice-libretro", "grpp")) {
    $pd = Join-Path $lic "patches\$core"
    New-Item -ItemType Directory -Force $pd | Out-Null
    Copy-Item (Join-Path $tp "patches\$core\*.patch") $pd
}
@"
SOURCE
======

The complete source of this collection - our programs and every change we made to the code of others - is in the
Gridrunner Collection's repository on GitHub. Our own code is MIT No Attribution (LICENSE); retro8.exe contains
reSID and is distributed under the GNU GPL, version 2 or later.

  src\                            the launcher, retro8 (the 8-bit versions and our native machines), sgr (Super
                                  Gridrunner), the Steam games' helpers (ma, grrev)
  third_party\resid\              reSID (GPL-2+), unchanged
  third_party\zlib\               zlib 1.2.7 inflate, unchanged
  third_party\patches\            our changes to the cores (also in patches\ here), applied by
                                  tools/get_third_party.sh to the exact upstream commits:
                                    VICE (libretro)      https://github.com/libretro/vice-libretro at 9dba3735
                                    Atari800 (libretro)  https://github.com/libretro/libretro-atari800 at 87ed799f
                                    Gridrunner++ Enhanced https://github.com/Frogacuda/Gridrunner-Enhanced-Edition
                                                         at 5e7a8f98
                                    Musashi              https://github.com/kstenerud/Musashi at 313ebf1b
                                    touchHLE (MPR fork)  https://github.com/jedeyesniv-art/MinotaurProjectRemastered-touchHLE
                                                         at 92fe9f2a (Gridrunner iOS's exe)
  SDL 3.4.16 is used unmodified.
"@ | Set-Content -Encoding ascii (Join-Path $lic "SOURCE.txt")

if ($Release) {
$gamesText = @"
  GRIDRUNNER / MATRIX / VOIDRUNNER   retro8.exe (VIC-20, C64, C16, Atari 8-bit)   game\ (see below)
  SUPER GRIDRUNNER (Atari ST, Amiga) sgr.exe                                      game\ (see below)
  GRIDRUNNER++                       grpp\ (Frogacuda's Enhanced Edition; UP / DOWN: Arse on Fire)
  GRIDRUNNER iOS                     grios\Gridrunner.exe (touchHLE, the game included; its saves beside it)
  GRIDRUNNER REVOLUTION              your Steam copy; the launcher puts grrev\d3d9.dll next to it
                                     (borderless, 60 fps, B backs out of menus, the visualiser hears the music)
  GRIDRUNNER 2018                    your Steam copy (Minotaur Arcade Volume 1); the launcher puts ma\d3d11.dll and
                                     ma\opengl32.dll next to it (display modes, graphics fix, no mouse pointer)

Apart from Gridrunner iOS, NO GAMES ARE INCLUDED: bring your own. game\PUT YOUR GAMES HERE.txt says what goes where; the launcher greys out a
version until its file is there and says what it is looking for.

Settings, saves and save states live in userdata\ (made on first start).
Licences and where the source is: licences\. The games are (c) Jeff Minter / Llamasoft.
"@
} else {
$gamesText = @"
  GRIDRUNNER / MATRIX / VOIDRUNNER   retro8.exe (C64, VIC-20, C16, Atari 8-bit)   game\
  SUPER GRIDRUNNER (Atari ST)        sgr.exe                                      game\Llamatron ST.msa
  SUPER GRIDRUNNER (Amiga)           sgr.exe --amiga (UP / DOWN on its panel)     game\super-gridrunner-amiga.zip
  GRIDRUNNER++                       grpp\ (Frogacuda's Enhanced Edition; UP / DOWN: Arse on Fire)
  GRIDRUNNER iOS                     grios\Gridrunner.exe (touchHLE; its saves beside it)
  GRIDRUNNER REVOLUTION              your Steam copy; the launcher puts grrev\d3d9.dll next to it
                                     (borderless, 60 fps, B backs out of menus, the visualiser hears the music)
  GRIDRUNNER 2018                    your Steam copy (Minotaur Arcade Volume 1); the launcher puts ma\d3d11.dll and
                                     ma\opengl32.dll next to it (display modes, graphics fix, no mouse pointer)

Settings, saves and save states live in userdata\. This folder is a private copy: do not share it.
"@
}

@"
GRIDRUNNER COLLECTION
=====================
Run GridrunnerCollection.exe. LEFT / RIGHT picks a game; UP / DOWN picks its version (VIC-20 / C16, C64, Atari);
A starts it. The 8-bit games' menus have an ENHANCED section: Enhanced mode off plays the original as it was.
Each game runs fullscreen and comes back to the launcher when you quit. Back (View) opens the game's menu (settings,
save states, quit to the launcher) - in every game here, also the Steam ones and Gridrunner++ / iOS (the game pauses under it).

$gamesText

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

$files = Get-ChildItem $dist -Recurse -File
$size = ($files | Measure-Object Length -Sum).Sum / 1MB
Write-Host ("{0}: {1} ({2:N0} MB)" -f $(if ($Release) { "release folder" } else { "play folder" }), $dist, $size)

if ($Release) {
    # Safety: nothing of the owner's may be in a public package - no game images (grios\Gridrunner.exe, the iOS game,
    # is allowed: the owner has permission), no saves, states or settings.
    $bad = $files | Where-Object {
        $_.Extension -in @(".prg", ".t64", ".d64", ".tap", ".atr", ".xex", ".msa", ".st", ".adf", ".ipa", ".state",
                           ".bak") -or
        ($_.Extension -eq ".zip") -or
        ($_.FullName -match "\\grios\\" -and $_.Name -ne "Gridrunner.exe") -or
        ($_.FullName -match "\\(game|userdata)\\" -and $_.Name -notlike "PUT * HERE.txt") }
    if ($bad) { $bad | ForEach-Object { Write-Host "  NOT ALLOWED: $($_.FullName)" }; Write-Error "game or owner files in the release" }
    $zip = Join-Path $repo ("dist\GridrunnerCollection-{0}.zip" -f (Get-Date -Format "yyyy-MM-dd"))
    . (Join-Path $PSScriptRoot "zip_folder.ps1")
    Write-ZipFolder $dist $zip
    Write-Host ("release zip: {0} ({1:N1} MB)" -f $zip, ((Get-Item $zip).Length / 1MB))
}
