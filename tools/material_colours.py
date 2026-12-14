"""Edit an embedded GLB's materials with F5 or explicit sRGB colours."""
import argparse
import copy
import io
from pathlib import Path
import re
import secrets
import struct
import time

from prepare_character import check, read, write


def linear(x):
    x /= 255
    return x / 12.92 if x <= .04045 else ((x + .055) / 1.055) ** 2.4


def srgb(x):
    return round(255 * (12.92 * x if x <= .0031308 else 1.055 * x ** (1 / 2.4) - .055))


def catalog(doc):
    rows = {}
    for i, mat in enumerate(doc.get("materials", [])):
        pbr = mat.get("pbrMetallicRoughness", {})
        factor = pbr.get("baseColorFactor", [1.] * 4)
        check(isinstance(factor, list) and len(factor) == 4 and
              all(type(x) in (float, int) and 0 <= x <= 1 for x in factor), "Bad material factor")
        label = str(mat.get("name") or f"Material {i + 1}")
        label = "".join(c if " " <= c <= "~" and c not in "|\\" else " " for c in label)
        name = " ".join(label.split())[:52] or f"Material {i + 1}"
        rows[i] = (bytes(map(srgb, factor[:3])).hex().upper(), name)
    check(rows, "No explicit materials in this GLB")
    return rows


def pick(items, index):
    check(type(index) is int and 0 <= index < len(items), "Invalid texture reference")
    return items[index]


def dye(doc, buf, pbr, rgb, mask):
    """Clone a base map for one material, retaining UV transforms, sampler and alpha."""
    import numpy as np
    from PIL import Image

    info = pbr["baseColorTexture"]
    texture = copy.deepcopy(pick(doc["textures"], info["index"]))
    check(not texture.get("extensions"), "Use an embedded PNG or JPEG texture")
    image = pick(doc["images"], texture["source"])
    view = pick(doc["bufferViews"], image["bufferView"])
    off, size = view.get("byteOffset", 0), view["byteLength"]
    check(view["buffer"] == 0 and type(off) is type(size) is int and off >= 0 and
          0 < size <= 32 << 20 and off + size <= doc["buffers"][0]["byteLength"], "Invalid image range")
    with Image.open(io.BytesIO(buf[off:off + size]), formats=["PNG", "JPEG"]) as im:
        check(max(im.size) <= 4096 and getattr(im, "n_frames", 1) == 1, "Use a single image up to 4096 square")
        pixels = np.array(im.convert("RGBA"))
    active = pixels[:, :, 3] > 0
    if mask is not None:
        with Image.open(mask, formats=["PNG"]) as m:
            check(m.size == (pixels.shape[1], pixels.shape[0]) and m.mode in ("L", "1"),
                  "Use a matching grayscale PNG mask")
            active &= np.asarray(m.convert("L")) >= 128
    check(active.any(), "No visible pixels selected")
    # Bake the original linear multiplier into the untouched area of a masked map.
    # Without this, setting the factor to neutral also changes the rest of the face.
    factor = pbr.get("baseColorFactor", [1.] * 4)
    for channel in range(3):
        plane = pixels[:, :, channel]
        if mask is not None and factor[channel] != 1:
            lut = np.array([srgb(linear(x) * factor[channel]) for x in range(256)], dtype=np.uint8)
            plane[~active] = lut[plane[~active]]
    y = pixels[:, :, 0] * np.float32(.299)
    y += pixels[:, :, 1] * np.float32(.587)
    y += pixels[:, :, 2] * np.float32(.114)
    delta = y[active]
    delta -= np.median(delta)
    for channel, target in enumerate(rgb):
        pixels[:, :, channel][active] = np.clip(np.rint(target + delta), 0, 255)
    stream = io.BytesIO()
    Image.fromarray(pixels).save(stream, format="PNG")
    raw = stream.getvalue()
    check(len(buf) + len(raw) <= 120 << 20, "Edited textures exceed the GLB size limit")
    doc["bufferViews"].append(dict(buffer=0, byteOffset=len(buf), byteLength=len(raw)))
    buf.extend(raw)
    doc["buffers"][0]["byteLength"] = len(buf)
    buf.extend(bytes(-len(buf) % 4))
    doc["images"].append(dict(bufferView=len(doc["bufferViews"]) - 1, mimeType="image/png"))
    texture["source"] = len(doc["images"]) - 1
    doc["textures"].append(texture)
    info["index"] = len(doc["textures"]) - 1
    pbr["baseColorFactor"] = [1., 1., 1., factor[3]]


def apply(doc, data, edits, masks=None):
    masks = masks or {}
    rows = catalog(doc)
    check(edits and edits.keys() <= rows.keys() and masks.keys() <= edits.keys(), "Unknown or missing edit")
    for i, value in edits.items():
        check(re.fullmatch("[0-9A-Fa-f]{6}", value), "Use six sRGB hex digits")
        rgb = bytes.fromhex(value)
        pbr = doc["materials"][i].setdefault("pbrMetallicRoughness", {})
        if "baseColorTexture" in pbr:
            dye(doc, data, pbr, rgb, masks.get(i))
        else:
            check(i not in masks, "Masks require a base texture")
            alpha = pbr.get("baseColorFactor", [1.] * 4)[3]
            pbr["baseColorFactor"] = [linear(x) for x in rgb] + [alpha]


def choices(items):
    result = {}
    for arg in items:
        key, sep, value = arg.partition("=")
        check(sep and re.fullmatch("[0-9]{1,6}", key) and int(key) not in result and value,
              "Use one INDEX=VALUE per material")
        result[int(key)] = value
    return result


def exchange(folder, rows, timeout=900):
    check(folder.is_dir() and 1 <= len(rows) <= 96, "F5 needs a plugins folder and 1 to 96 materials")
    ticket = secrets.token_hex(16)
    request = folder / "modmee_materials.tsv"
    reply = folder / f"modmee_rgb_{ticket}.txt"
    content = ticket + "\n" + "".join(f"{value}\t{name}\n" for value, name in rows.values())
    with request.open("x", encoding="ascii", newline="\n") as f:
        f.write(content)
    try:
        print("Open F5 > Character > Imported materials, edit colours and choose Export colours.", flush=True)
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            if reply.is_file():
                with reply.open("r", encoding="ascii") as f:
                    lines = f.read(4097).splitlines()
                check(len(lines) == len(rows) + 1 and lines[0] == ticket and
                      all(re.fullmatch("-|[0-9A-F]{6}", v) for v in lines[1:]), "Invalid colour response")
                result = {i: value for i, value in enumerate(lines[1:]) if value != "-"}
                reply.unlink()
                return result
            time.sleep(.25)
        raise ValueError("F5 edit timed out")
    finally:
        if request.is_file() and request.stat().st_size == len(content) and request.read_bytes() == content.encode():
            request.unlink()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("model", type=Path)
    parser.add_argument("output", type=Path, nargs="?")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--plugins", type=Path, help="Open a session in the F5 Character tab")
    mode.add_argument("--set", dest="edits", metavar="INDEX=RRGGBB", action="append")
    parser.add_argument("--mask", metavar="INDEX=FILE.png", action="append", default=[])
    args = parser.parse_args()
    try:
        doc, data = read(args.model)
        rows = catalog(doc)
        for i, (code, name) in rows.items():
            print(f"{i:3}  #{code}  {name}")
        if not args.output and not (args.plugins or args.edits or args.mask):
            return
        check(args.output and not args.output.exists(), "Choose a new output GLB")
        masks = choices(args.mask)
        check(masks.keys() <= rows.keys(), "Unknown mask material")
        if args.plugins:
            edits = exchange(args.plugins, rows)
        else:
            edits = choices(args.edits or [])
        check(edits, "No changes selected")
        apply(doc, data, edits, masks)
        write(args.output, doc, data)
        print(f"Wrote {args.output}")
    except (ValueError, OSError, TypeError, KeyError, IndexError, AttributeError, struct.error, ImportError) as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    main()
