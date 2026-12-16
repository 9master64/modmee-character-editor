"""Publish a verified character, its module and finally the selected index."""
from pathlib import Path
import hashlib
import json
import os
import struct
import tempfile
import zlib

from slot_contract import unique_keys


def require(condition, message):
    if not condition:
        raise ValueError(message)


def check_catalogue(path):
    require(path.is_file(), "Missing character catalogue (modmee_people.txt)")
    with path.open("rb") as f:
        for raw in f:
            name = raw.partition(b"=")[0].strip()
            if name and not name.startswith((b"#", b";")):
                return
    raise ValueError("Empty character catalogue (modmee_people.txt)")


def verify_assets(slot, profile):
    """Check the exact meshes and texture bank the runtime will open."""
    root = slot / "kits/additem-arm3-f"
    name = profile["stem"] + "_whole"
    try:
        require((slot / "custom.txt").is_file(), "Missing character")
        with (root / "manifest.txt").open("rb") as stream:
            raw = stream.read(16385)
        require(len(raw) <= 16384 and raw.isascii() and b"\\" not in raw, "Invalid FR1 manifest")
        manifest = json.loads(raw.decode("ascii"), object_pairs_hook=unique_keys)
        expected = {name + suffix for suffix in ("", "+hi", "+lo")}
        require(type(manifest) is dict and manifest.keys() == expected, "Wrong mesh set")
        records = (root / "additem.txt").read_text(encoding="utf-8").splitlines()
        require([s for s in records if s.startswith("kit ")] ==
                [f"kit {profile['kit']:08x} {profile['stem']}"], "Wrong character kit")
        files = []
        for stem in expected:
            record = manifest[stem]
            mesh = root / (stem + ".zdd")
            size = mesh.stat().st_size
            require(type(record) is dict and record.keys() in (
                {"sha256", "bytes"}, {"sha256", "bytes", "joaat_at"}
            ), f"Invalid mesh fields for {stem}")
            require(type(record["bytes"]) is int and 0 < size == record["bytes"],
                    f"Wrong mesh size for {stem}")
            if "joaat_at" in record:
                offset = record["joaat_at"]
                require(type(offset) is int and 0 <= offset <= size - 4,
                        f"Mesh offset outside {stem}")
            with mesh.open("rb") as src:
                actual = hashlib.file_digest(src, "sha256").hexdigest()
            require(actual == record["sha256"], f"Changed mesh for {stem}")
            files.append(f"file {stem}.zdd {size}")
        require(sorted(s for s in records if s.startswith("file ")) == sorted(files),
                "Mesh list differs from manifest")
        bank = slot / "pack/variants.ttpf"
        size = bank.stat().st_size
        require(131072 <= size <= 16777216 and size % 256 == 0, "Invalid atlas length")
        data = bank.read_bytes()
        require(len(data) == size and data[:4] == b"RDS5" and data[256:260] == b"ETPF" and
                list(struct.unpack_from("<5Q", data, 352)) == sorted(profile["keys"]),
                "Wrong atlas for this slot")
        label = ["CUSTOM", "MODEL", "ATLAS"]
        require((slot / "asked.txt").read_text().split() == label and
                (slot / "pack/verified.txt").read_text().split() ==
                [str(size), str(zlib.crc32(data)), *label], "Atlas verification failed")
    except (FileNotFoundError, KeyError, TypeError) as err:
        raise ValueError("Incomplete character assets") from err


def verify_slot(slot, profile):
    # A standalone conversion has no game catalogue. A playable slot needs it.
    check_catalogue(slot / "modmee_people.txt")
    verify_assets(slot, profile)


def select(folder, profile):
    index = profile["i"]
    verify_slot(folder / str(index), profile)
    module = folder.parent / f"modmee_character_{index}.asi"
    require(module.is_file() and module.stat().st_size > 0, "Missing character module")
    with tempfile.NamedTemporaryFile("w", dir=folder, delete=False) as f:
        pending = Path(f.name)
    try:
        with pending.open("w", encoding="ascii") as f:
            f.write(f"{index} {profile['kit']}\n")
            f.flush()
            os.fsync(f.fileno())
        pending.replace(folder / "selected.txt")
    finally:
        pending.unlink(missing_ok=True)


def publish(ready, module, folder, profile):
    """Only roll back objects created by this attempt, never a pre-existing slot."""
    target = folder / str(profile["i"])
    dest = folder.parent / f"modmee_character_{profile['i']}.asi"
    verify_slot(ready, profile)
    require(module.is_file() and module.stat().st_size > 0, "Missing staged module")
    require(not os.path.lexists(dest) and not os.path.lexists(target), "Slot already occupied")
    # Reserve the index across simultaneous conversions. All files live on
    # the same volume. The module is published only after the directory.
    lock = folder / f".install-{profile['i']}"
    lock.mkdir()
    try:
        require(not os.path.lexists(target), "Slot already occupied")
        ready.rename(target)
        installed = False
        try:
            if os.name == "nt":
                module.rename(dest)
            else:
                os.link(module, dest)
            installed = True
            select(folder, profile)
        except BaseException:
            if installed:
                if os.name == "nt":
                    dest.rename(module)
                else:
                    dest.unlink()
            target.rename(ready)
            raise
    finally:
        lock.rmdir()
