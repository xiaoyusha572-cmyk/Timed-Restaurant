"""Check copied runtime files from the repository root, before packaging."""
from pathlib import Path
import argparse
import filecmp

parser = argparse.ArgumentParser()
parser.add_argument("output", type=Path)
parser.add_argument("--require-music", action="store_true")
args = parser.parse_args()
output = args.output
sources = Path("Resources")
required = {"atelier/" + name + ".png" for name in (
    "portraits", "kitchen_rooms", "noon", "dusk", "island", "signs",
    "prep_benches", "shop", "dusk_trim", "noon_trim", "lantern", "walls_detail")}
required.add("atelier/kenney/License.txt")
# The A-only scene predates the order HUD and WAV sound bank.
if Path("Classes/OrderFlow/round_hud.cpp").exists():
    required.update("food_art/" + name + ".png" for name in ("raw", "prepared", "hot", "plated"))
    required.update(("player/step.wav", "player/bump.wav", "workstation/chop.wav",
                     "workstation/steam.wav", "OrderCues/serve.wav", "OrderCues/bonus.wav"))
    required.update(p.relative_to(sources).as_posix() for p in sources.rglob("*.wav"))
else:
    required.update(("player/step.ogg", "player/bump.ogg", "workstation/chop.ogg"))
if Path("Classes/background_music.cpp").exists() or args.require_music:
    required.add("music/NOTICE.txt")
    if args.require_music or (sources / "music/kitchen-loop.wav").exists():
        required.add("music/kitchen-loop.wav")
    else:
        print("No locally imported BGM. This is a smoke-test build only.")

errors = []
exe = output / "KitchenGame.exe"
if not exe.is_file() or not exe.stat().st_size:
    errors.append(str(exe))
if not any(p.is_file() and p.stat().st_size for p in output.glob("*.dll")):
    errors.append("runtime DLLs")
for name in sorted(required):
    src, dst = sources / name, output / "Resources" / name
    if not (src.is_file() and src.stat().st_size and dst.is_file()
            and filecmp.cmp(src, dst, shallow=False)):
        errors.append(name)
if errors:
    raise SystemExit("Missing, empty or inconsistent runtime files: " + ", ".join(errors))
print(f"Verified executable, DLL presence and {len(required)} resources.")
