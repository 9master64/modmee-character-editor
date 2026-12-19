"""Run the fast, game-free Modmee regression checks from any directory."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import subprocess
import sys
import time


ROOT = Path(__file__).resolve().parents[1]
CHECKS = ("core", "file_contracts", "runtime", "mesh_delivery", "face_refresh", "face_hosts", "iris_renderer", "known_setup", "browser_lifecycle", "iris_any", "barber_swaps",
          "gameplay_idle", "camera_release", "phone_cam", "tick_timing", "live_editor", "lead_scan", "wardrobe_slices", "rebuild", "wheel", "jason_wardrobe", "bed_body", "world_copy", "persistence", "garment", "preview_trace", "appearance_session", "import_switch", "jason_retry", "jason_timeline", "lucia_style", "tryon", "surprise",
          "palettes", "isolation", "editor_pose", "clothcolour", "face_copy", "copy_modes", "bodysteal", "bodyback", "body_tabs", "sliders",
          "garment_studio")


def run(name):
    start = time.monotonic()
    result = subprocess.run(
        [sys.executable, "-B", str(ROOT / "tests" / (name + ".py"))],
        cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
    )
    return name, result.returncode, result.stdout, time.monotonic() - start


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("-j", "--jobs", type=int, default=3, help="parallel test processes")
    parser.add_argument("--all", action="store_true", help="run every offline suite, including the importer tests")
    parser.add_argument("checks", nargs="*", help="suite names without .py (default: quick checks)")
    args = parser.parse_args()
    if args.jobs < 1:
        parser.error("jobs must be positive")
    if args.all and args.checks:
        parser.error("choose either --all or individual suite names")
    available = sorted(p.stem for p in (ROOT / "tests").glob("*.py") if not p.name.startswith("_"))
    selected = available if args.all else list(dict.fromkeys(args.checks or CHECKS))
    for name in selected:
        if name not in available:
            parser.error("unknown check " + name)
    failures = []
    start = time.monotonic()
    with ThreadPoolExecutor(max_workers=min(len(selected), args.jobs)) as pool:
        for name, result, output, seconds in pool.map(run, selected):
            if result:
                failures.append(name)
            print(f"[{'FAIL' if result else 'PASS'}] {name} ({seconds:.2f}s)", flush=True)
            print(output.rstrip(), flush=True)
    print(f"Offline checks passed {len(selected)-len(failures)}/{len(selected)} in {time.monotonic()-start:.2f}s")
    if failures:
        print("Failed checks", ", ".join(failures), file=sys.stderr)
    return int(bool(failures))


if __name__ == "__main__":
    raise SystemExit(main())
