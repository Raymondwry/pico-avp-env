"""Render every bundled Stage variant on a connected headset and save first frames."""
import argparse
import re
import struct
import subprocess
import zipfile
import zlib
from pathlib import Path

PACKAGE = "local.pico.horizon.stage56"
ACTIVITY = PACKAGE + "/local.pico.horizon.HorizonStage"


def variants(apk, installed=False):
    with zipfile.ZipFile(apk) as archive:
        names = set(archive.namelist())
        if installed:
            for line in archive.read("assets/catalog.txt").decode().splitlines():
                if not line.strip():
                    continue
                key, _, night, *_ = line.split()
                if f"assets/scene/{key}/scene.json" not in names:
                    yield f"maps/{key}/{'Day' if key == 'Starfish' else 'Sky'}.ktx"
                    if night == "1":
                        yield f"maps/{key}/Night.ktx"
        for entry in sorted(names):
            match = re.fullmatch(r"assets/scene/([A-Za-z]+)/scene.json", entry)
            if not match:
                continue
            key = match[1]
            for mode in (("Day" if key == "Starfish" else "Sky"), "Night"):
                path = f"maps/{key}/{mode}.ktx"
                if mode == "Night" and key == "Jellyfish":
                    continue
                archive.getinfo("assets/" + path)
                yield path


def verify_eyes(image, seen):
    from PIL import Image
    import hashlib
    with Image.open(image) as pair:
        if pair.size != (1280, 2560):
            raise ValueError(f"Invalid capture dimensions: {image}")
        # Test core coverage independently from scene content. A uniform
        # surface can occupy the entire center of a valid stereo capture.
        slot = None
        for y in (0, 1280):
            if "A" in pair.getbands():
                alpha = pair.getchannel("A")
                centers = [alpha.getpixel((640, y + 320 + 640 * i)) for i in range(2)]
                if sorted(centers) != [0, 255]:
                    raise ValueError(f"Invalid gaze plane coverage at {image}: {centers}")
                current = centers.index(255)
                if slot is not None and slot != current:
                    raise ValueError(f"Stereo planes out of sync at {image}")
                slot = current
                top = y + 640 * slot
                # The 1680-wide patch occupies 1680/1728 of the slot.
                # Verify the opaque diagonals as well as the central axes.
                core = (280, top + 140, 1000, top + 500)
                if alpha.crop(core).getextrema() != (255, 255):
                    raise ValueError(f"Transparent gaze core at {image} y={y}")
                if not all(0 < alpha.getpixel((x, top + row)) < 255
                           for x in (160, 1120) for row in (80, 560)):
                    raise ValueError(f"Clipped gaze feather at {image} y={y}")
                if any(alpha.getpixel((x, top + row))
                       for x, row in ((8, 320), (1271, 320), (640, 4), (640, 635))):
                    raise ValueError(f"Nontransparent gaze guard at {image} y={y}")
                box = (0, top, 1280, top + 640)
            else:
                box = (0, y, 1280, y + 1280)
            eye = pair.crop(box).convert("RGB")
            if all(low == high for low, high in eye.getextrema()):
                raise ValueError(f"Blank eye at {image} y={y}")
            digest = hashlib.sha256(eye.tobytes()).digest()
            if digest in seen:
                raise ValueError(f"Duplicate eye at {image} y={y} and {seen[digest]}")
            seen[digest] = (image, y)


def adb(*args, timeout=20):
    return subprocess.check_output(["adb", *args], text=True, timeout=timeout).strip()


def capture(path, output):
    name = path[5:-4].replace("/", "-") + ".png"
    start = adb("shell", "date '+%m-%d %H:%M:%S.000'")
    adb("shell", "input", "keyevent", "KEYCODE_WAKEUP")
    adb("shell", "am", "start", "-W", "-n", ACTIVITY, "--es", "path", path,
        "--ez", "capture", "true")
    line = adb("logcat", "-T", start, "-m", "1", "-e",
               f"capture ready {re.escape(name)}|stage failure|FATAL EXCEPTION|capture=[1-9]",
               "-s", "HorizonStage", "Horizon", "AndroidRuntime")
    if "capture ready " + name not in line:
        raise RuntimeError(line)
    image = output / name
    adb("pull", f"/sdcard/Android/data/{PACKAGE}/files/{name}", str(image))
    data = image.read_bytes()
    if (data[:8] != b"\x89PNG\r\n\x1a\n" or not data.endswith(b"IEND\xaeB`\x82")
            or struct.unpack(">II", data[16:24]) != (1280, 2560)):
        raise ValueError(f"Incomplete stereo capture: {image}")
    print("OK", path, flush=True)
    return zlib.crc32(data)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("apk", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--installed", action="store_true",
                        help="Also test the catalog (all packs must already be installed)")
    parser.add_argument("--verify-eyes", action="store_true",
                        help="Check for blank and duplicate eyes using Pillow")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    paths = list(variants(args.apk, args.installed))
    if len(paths) not in (4, 21):
        raise ValueError(f"Unexpected number of environments: {len(paths)} variants")
    # Start with a different scene if the first scene is already active.
    recent = adb("logcat", "-d", "-s", "HorizonStage")
    active = re.findall(r"ready (maps/\w+/\w+\.ktx)", recent)
    if active and active[-1] == paths[0]:
        paths.reverse()
    seen, eyes = {}, {}
    for scene in paths:
        checksum = capture(scene, args.output)
        if args.verify_eyes:
            verify_eyes(args.output / (scene[5:-4].replace("/", "-") + ".png"), eyes)
        if checksum in seen:
            raise ValueError(f"Duplicate capture: {scene} and {seen[checksum]}")
        seen[checksum] = scene
