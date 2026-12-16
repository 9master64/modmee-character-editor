"""Offline release invariants. Uses synthetic binaries and a disposable runtime ZIP."""
from pathlib import Path
import sys
import tempfile
from zipfile import ZipFile
import hashlib

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "tools"))
import package_universal as u

with tempfile.TemporaryDirectory() as tmp:
    base = Path(tmp)
    build = base / "Release"
    build.mkdir()
    host = base / "runtime.zip"
    with ZipFile(host, "w") as z:
        for name in (*u.RUNTIME, "xinput1_4.dll", "vise.ini", "plugins/vise-menu-settings.json"):
            z.writestr(u.lmb.VISE_ROOT+name, name.encode())
    for k in u.lmb.BINARIES:
        (build / k).write_bytes(b"MZ"+bytes(58)+(64).to_bytes(4,"little")+b"PE\0\0d\x86"+k.encode())
    for name in ("modmee_character_1.asi", "modmee.ini", "modmee.log", "save.dat", "model.glb"):
        (build / name).write_bytes(b"private")
    folder = base / "stage"
    try:
        u.stage(build, host, folder)
    except ValueError:
        assert not folder.exists()
    else:
        raise AssertionError("unverified runtime")
    # Pin only the test process to the synthetic archive.
    u.lmb.VISE_SHA256 = hashlib.sha256(host.read_bytes()).hexdigest()
    u.stage(build, host, folder)
    listed = {}
    for line in (folder/u.MANIFEST).read_text().splitlines():
        checksum, name = line.split("  ")
        content = (folder/"payload"/name).read_bytes()
        assert hashlib.sha256(content).hexdigest() == checksum
        assert name.split("/",1)[1] not in listed and content != b"private"
        listed[name.split("/",1)[1]] = name
    assert len(listed)==21
    assert set(u.EDITOR)=={p.name for p in (root/"plugins").iterdir() if p.is_file()}
    assert {p for p in listed if p.startswith("licenses/")} == {
        "licenses/VISE.txt", "licenses/Luau.txt", "licenses/vicehook.txt"}
    assert "xinput1_4.dll" not in listed
    assert not any(p.endswith((".ini", ".cmd", ".ps1", ".log")) for p in listed)
    assert "plugins/modmee.asi" in listed and "plugins/modmee_core/character.bin" in listed
    assert u.archive({"a":b"1","b":b"2"}) == u.archive({"b":b"2","a":b"1"})
    (build/"modmee.asi").write_bytes(b"MZbad")
    try:
        u.payload(build,host)
    except ValueError:
        pass
    else:
        raise AssertionError("unverified Windows architecture")
print("PASS single payload, Windows x64, VISE pin, licenses, portable paths and private-file exclusion")
