"""Run with NumPy and Pillow. All assets are made in a temporary directory."""
from pathlib import Path
import copy
import io
import sys
import tempfile
from unittest.mock import patch

import numpy as np
from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from material_colours import apply, catalog, choices, exchange, linear, srgb
from prepare_character import read, write


def rejects(fn):
    try:
        fn()
    except (ValueError, FileExistsError):
        return
    raise AssertionError("Unsafe or invalid input accepted")


def sample():
    pixels = np.zeros((8, 8, 4), dtype=np.uint8)
    pixels[:, :, :3] = np.arange(8).reshape(8, 1, 1) * 24 + 30
    pixels[:, :, 3] = 255
    pixels[0, 0] = [24, 155, 92, 0]
    pixels[5, 5, 3] = 192
    buf = io.BytesIO()
    Image.fromarray(pixels).save(buf, format="PNG")
    data = bytearray(buf.getvalue())
    shared = {"baseColorTexture": {"index": 0, "texCoord": 1}, "metallicFactor": 0.3}
    doc = dict(asset=dict(version="2.0"), buffers=[dict(byteLength=len(data))],
               bufferViews=[dict(buffer=0, byteLength=len(data))],
               images=[dict(bufferView=0, mimeType="image/png")],
               textures=[dict(source=0, sampler=0)], samplers=[{}],
               materials=[dict(name="Iris", pbrMetallicRoughness=copy.deepcopy(shared)),
                          dict(name="Tee", pbrMetallicRoughness=copy.deepcopy(shared)),
                          dict(name="Shoe", pbrMetallicRoughness=dict(baseColorFactor=[1, 0, 0, .3]))])
    data.extend(bytes(-len(data) % 4))
    return doc, data, pixels


def pixels_of(doc, buf, slot):
    tex = doc["materials"][slot]["pbrMetallicRoughness"]["baseColorTexture"]
    assert tex["texCoord"] == 1
    ref = doc["textures"][tex["index"]]
    assert ref["sampler"] == 0
    view = doc["bufferViews"][doc["images"][ref["source"]]["bufferView"]]
    start = view.get("byteOffset", 0)
    assert start % 4 == 0
    raw = buf[start:start + view["byteLength"]]
    with Image.open(io.BytesIO(raw)) as im:
        return np.array(im)


with tempfile.TemporaryDirectory() as temp:
    root = Path(temp)
    source = root / "original.glb"
    doc, data, pixels = sample()
    write(source, doc, data)
    original = source.read_bytes()
    assert all(srgb(linear(x)) == x for x in range(256))
    for rgb in ["000000", "FFFFFF", "00C8FF", "E86507", "FF0000", "00FF00", "0000FF"]:
        out = root / (rgb + ".glb")
        model, binary = read(source)
        apply(model, binary, {1: rgb, 2: rgb})
        write(out, model, binary)
        model, binary = read(out)
        assert model["materials"][0] == doc["materials"][0]
        assert model["materials"][1]["pbrMetallicRoughness"]["metallicFactor"] == .3
        assert binary[:len(data)] == data
        assert np.array_equal(pixels_of(model, binary, 0), pixels)
        dyed = pixels_of(model, binary, 1)
        assert np.array_equal(dyed[:, :, 3], pixels[:, :, 3])
        assert np.array_equal(dyed[0, 0], pixels[0, 0])
        assert np.ptp(dyed[:, :, :3].astype(float).mean(axis=2)) > 10
        median = np.median(dyed[dyed[:, :, 3] > 0, :3], axis=0)
        assert np.array_equal(median, list(bytes.fromhex(rgb))), (rgb, median)
        assert model["materials"][2]["pbrMetallicRoughness"]["baseColorFactor"][3] == .3
        assert catalog(model)[2][0] == rgb
        assert source.read_bytes() == original
    m = np.zeros((8, 8), dtype=np.uint8)
    m[2:6, 2:6] = 255
    m[3:5, 3:5] = 0
    mask = root / "iris.png"
    Image.fromarray(m).save(mask)
    edited, binary = read(source)
    apply(edited, binary, {0: "00C8FF"}, {0: mask})
    eye = pixels_of(edited, binary, 0)
    assert np.array_equal(eye[m == 0], pixels[m == 0])
    assert np.all(eye[m != 0, 2] > eye[m != 0, 0])
    assert np.array_equal(pixels_of(edited, binary, 1), pixels)
    rejects(lambda: write(source, doc, data))
    rejects(lambda: choices(["1=000000", "01=ffffff"]))
    rejects(lambda: apply(doc, data, {3: "FFFFFF"}))
    rejects(lambda: apply(doc, data, {1: "FAKE"}))
    rejects(lambda: apply(doc, data, {2: "FFFFFF"}, {2: mask}))
    Image.new("L", (2, 2)).save(mask)
    rejects(lambda: apply(doc, data, {1: "FFFFFF"}, {1: mask}))
    doc["textures"][0]["source"] = -1
    rejects(lambda: apply(doc, data, {1: "FFFFFF"}))
    ticket = "ab" * 16
    reply = root / f"modmee_rgb_{ticket}.txt"
    reply.write_text("cd"*16 + "\n000000\n-\n-\n")
    with patch("material_colours.secrets.token_hex", return_value=ticket):
        rejects(lambda: exchange(root, catalog(doc)))
    assert not (root / "modmee_materials.tsv").exists()
    assert source.read_bytes() == original
    print("PASS shared images, masks, alpha, 7 dyes, sRGB round trips, invalid inputs and source protection")
