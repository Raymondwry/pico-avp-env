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
        for y in (0, 1280):
            eye = pair.crop((0, y, 1280, y + 1280)).convert("RGB")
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
