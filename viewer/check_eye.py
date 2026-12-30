"""Save a headset eye buffer and flag blank frames, not visual fidelity."""
import re
import subprocess
import sys
from pathlib import Path
from PIL import Image


def check(image, output):
    preview = image.copy()
    preview.thumbnail((1024, 1024))
    preview.save(output)
    gray = preview.convert("L")
    visible = sum(gray.histogram()[12:]) / (gray.width * gray.height)
    print(f"{output.name}: visible={visible:.1%}")
    return visible >= 0.05 and gray.getextrema()[0] != gray.getextrema()[1]


def main(adb, path, folder):
    scene, mode = path.split("/")
    logs = sys.stdin.read()
    vk = "vulkan maps/" in logs
    ext = "bgra" if vk else "rgba"
    package = "local.pico.horizon.vulkan" if vk else "local.pico.horizon"
    root = f"/sdcard/Android/data/{package}/files"
    if not re.search(rf"capture (?:.*/)?{scene}(?:-\d+x\d+\.bgra)?$", logs, re.M):
        sys.exit("Missing capture confirmation")
    if vk:
        sizes = re.findall(rf"capture (?:.*/)?{scene}-(\d+)x(\d+)\.bgra$", logs, re.M)[-1:]
    else:
        files = subprocess.check_output([adb, "shell", "ls", root], text=True)
        sizes = re.findall(rf"^{scene}-(\d+)x(\d+)\.{ext}$", files, re.M)
    if len(sizes) != 1:
        sys.exit("Missing or ambiguous eye buffer")
    w, h = map(int, sizes[0])
    raw = subprocess.check_output([adb, "exec-out", "cat", f"{root}/{scene}-{w}x{h}.{ext}"])
    if len(raw) != w * h * 4:
        sys.exit("Incomplete eye buffer")
    image = Image.frombytes("RGB", (w, h), raw, "raw", "BGRX" if vk else "RGBX")
    if vk and "direct sRGB" not in logs:
        image = image.point([round(255 * (i / 255) ** (1 / 2.2)) for i in range(256)] * 3)
    elif not vk:
        image = image.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
    if not check(image, Path(folder) / f"{scene}-{mode}.png"):
        sys.exit("Blank or nearly black frame; inspect screenshot")


if __name__ == "__main__":
    main(*sys.argv[1:])
