"""Build an LMB-root test ZIP without changing an installation."""
import argparse
import hashlib
from pathlib import Path
import zipfile

# Official Windows runner bundle, https://github.com/letilav0/VISE/releases/tag/v0.6.2
VISE_SHA256 = "55b56d9967b983a8c5e0f09a433e051b9914887eb33e6e427603b5f421fc5cb2"
VISE_ROOT = "VISE-Runner-Bundle-0.6.2-windows-x64/"
# LMB has its own bootstrap, input, configuration and scripts.
RUNTIME = (
    "vise_core.dll", "vise-bundle.json", "ViceHook.dll",
    "licenses/VISE.txt", "licenses/Luau.txt", "licenses/vicehook.txt",
    "profiles/1.0.2.1.json", "profiles/natives.1.0.2.1.json",
    "plugins/vise-menu.asi", "plugins/vise-vfs.asi", "plugins/vise-luau.asi",
)
ROOT = Path(__file__).resolve().parents[1]
BINARIES = {
    "modmee.asi": "modmee.asi",
    "modmee_core.dll": "modmee_core/modmee_core.dll",
    "character.bin": "modmee_core/character.bin",
}


def package(build, output, vise=None):
    payload = {}
    if vise:
        with vise.open("rb") as f:
            if hashlib.file_digest(f, "sha256").hexdigest() != VISE_SHA256:
                raise ValueError("Expected the unmodified VISE 0.6.2 Windows runner bundle")
            f.seek(0)
            with zipfile.ZipFile(f) as bundle:
                for path in RUNTIME:
                    payload[path] = bundle.read(VISE_ROOT + path)
    for name, dest in BINARIES.items():
        data = (build / name).read_bytes()
        if data[:2] != b"MZ":
            raise ValueError(f"Missing Windows build for {name}")
        payload["plugins/" + dest] = data
    # Only shipped data. Never include personal settings, models or saves.
    for pattern in ("modmee_controls_default*.txt", "modmee_people.txt",
                    "modmee_language*.tsv", "modmee_src_shape.txt"):
        for path in sorted((ROOT / "plugins").glob(pattern)):
            payload["plugins/" + path.name] = path.read_bytes()
    with zipfile.ZipFile(output, "x", zipfile.ZIP_DEFLATED) as archive:
        for name, data in payload.items():
            archive.writestr("bin/vise/" + name, data)
        for name in ("README.md", "REBUILD.md", "LICENSE", "NOTICE.md",
                     "NOTICE-Z-ROX.md", "NOTICE-wardrobe.md"):
            archive.write(ROOT / name, "Modmee-docs/" + name)
        archive.writestr("Modmee-docs/SHA256SUMS.txt", "".join(
            f"{hashlib.sha256(data).hexdigest()}  bin/vise/{name}\n"
            for name, data in payload.items()))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path, help="CMake Release directory")
    parser.add_argument("output", type=Path, help="New output ZIP")
    parser.add_argument("--vise", type=Path, help="Include the VISE 0.6.2 runtime from its official Windows ZIP")
    args = parser.parse_args()
    package(args.build, args.output, args.vise)
