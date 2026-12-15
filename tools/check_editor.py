"""Run the fast, game-free Modmee regression checks from any directory."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import subprocess
import sys
import time


ROOT = Path(__file__).resolve().parents[1]
CHECKS = ("wheel", "jason_wardrobe", "bed_body", "world_copy", "garment", "tryon", "surprise",
          "palettes", "isolation", "editor_pose", "clothcolour", "face_copy", "copy_modes", "bodysteal", "bodyback", "body_tabs", "sliders")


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
    parser.add_argument("checks", nargs="*", help="optional subset of " + ", ".join(CHECKS))
    args = parser.parse_args()
    if args.jobs < 1:
        parser.error("jobs must be positive")
    selected = list(dict.fromkeys(args.checks or CHECKS))
    for name in selected:
        if name not in CHECKS:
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
