r"""The launcher's sounds, from Gridrunner iOS (owner, 2026-12-04: "the shot sound "swsh" ... and then when starting a
game, the twinkle of collecting a powerup"; the shot at half its level): copies them out of the Gridrunner 1.2 IPA
into art/sounds/ as the launcher's shared stings - move.wav (the selection moves) and launch.wav (a game starts). Not
in git (the game's); tools/package_collection.ps1 puts them in the play folder's sounds\.

Usage: python tools/launcher_sounds.py [path to the IPA]   (default: C:\Gridios\Gridrunner 0001.02.00.ipa)
"""
import array, io, os, sys, wave, zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
IPA = sys.argv[1] if len(sys.argv) > 1 else r"C:\Gridios\Gridrunner 0001.02.00.ipa"
PICKS = {"move.wav": ("acshoot2.wav", 0.5), "launch.wav": ("powerupget.wav", 1.0)}   # ours <- the app's, gain

out = os.path.join(ROOT, "art", "sounds")
os.makedirs(out, exist_ok=True)
with zipfile.ZipFile(IPA) as z:
    app = next(n for n in z.namelist() if n.startswith("Payload/") and n.endswith(".app/"))
    for ours, (theirs, gain) in PICKS.items():
        data = z.read(app + theirs)
        path = os.path.join(out, ours)
        if gain == 1.0:
            with open(path, "wb") as f:
                f.write(data)
        else:   # (16-bit PCM, as the app's are)
            with wave.open(io.BytesIO(data)) as w:
                params = w.getparams()
                assert params.sampwidth == 2, theirs
                s = array.array("h", w.readframes(params.nframes))
            s = array.array("h", (int(round(v * gain)) for v in s))
            with wave.open(path, "wb") as w:
                w.setparams(params)
                w.writeframes(s.tobytes())
        print(f"art/sounds/{ours} <- {theirs} x{gain}")
