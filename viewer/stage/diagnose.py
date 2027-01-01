"""Capture Stage diagnostic views and report coverage gaps on the host.

Uses the installed Horizon Stage package. Does not change rendering quality
settings. Atlas captures are reprojected with check_layers.py.
"""
import argparse
import subprocess
import time
from pathlib import Path

from check_layers import check

PACKAGE = "local.pico.horizon.stage56"
ACTIVITY = PACKAGE + "/local.pico.horizon.HorizonStage"
ADB = Path(__file__).resolve().parents[2] / "platform-tools" / "adb"
LAYERS = (
    "raw-e0.png", "raw-e1.png", "hd-e0.png", "hd-e1.png",
    "depth-base-e0.png", "depth-base-e1.png", "depth-hd-e0.png", "depth-hd-e1.png",
)


def adb(*args, timeout=30):
    return subprocess.check_output([str(ADB), *args], text=True, timeout=timeout).strip()


def wait_file(name, timeout=20):
    remote = f"/sdcard/Android/data/{PACKAGE}/files/{name}"
    deadline = time.time() + timeout
    while time.time() < deadline:
        adb("shell", "input", "keyevent", "KEYCODE_WAKEUP")
        try:
            adb("shell", "ls", remote)
            return remote
        except subprocess.CalledProcessError:
            time.sleep(0.6)
    raise RuntimeError(f"missing {name}")


def capture(path, output, extra):
    adb("shell", "am", "force-stop", PACKAGE)
    adb("shell", "input", "keyevent", "KEYCODE_WAKEUP")
    time.sleep(0.4)
    adb("logcat", "-c")
    adb("shell", "am", "start", "-W", "-n", ACTIVITY, "--es", "path", path,
        "--ez", "capture", "true", *extra)
    deadline = time.time() + 50
    atlas = None
    ready = "diagnose" not in extra
    while time.time() < deadline:
        adb("shell", "input", "keyevent", "KEYCODE_WAKEUP")
        log = adb("logcat", "-d", "-s", "HorizonStage:I", "Horizon:I")
        for line in log.splitlines():
            if "capture ready " in line:
                atlas = line.rsplit("capture ready ", 1)[-1].strip()
            if "diag layers ready" in line:
                ready = True
            if "stage failure" in line or "FATAL EXCEPTION" in line:
                raise RuntimeError(line)
        if atlas and ready:
            break
        time.sleep(0.6)
    if not atlas:
        raise RuntimeError("capture timed out")
    image = output / atlas
    adb("pull", wait_file(atlas), str(image))
    print("pulled", image)
    if ready:
        for name in LAYERS:
            try:
                adb("pull", wait_file(name, 4), str(output / name))
                print("pulled", output / name)
            except RuntimeError:
                print("missing", name)
    return image


def screenshot(output):
    dest = output / "system.png"
    try:
        raw = subprocess.check_output([str(ADB), "exec-out", "screencap", "-p"], timeout=15)
        dest.write_bytes(raw)
        print("pulled", dest, "bytes", len(raw))
    except (subprocess.CalledProcessError, subprocess.TimeoutExpired) as error:
        print("system screenshot failed", error)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("scene", help="maps/Mole/Night.ktx")
    parser.add_argument("output", type=Path)
    parser.add_argument("--pitch", type=float, default=-40)
    parser.add_argument("--yaw", type=float, default=0)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    extra = ["--ef", "probePitch", str(args.pitch), "--ez", "diagnose", "true"]
    if args.yaw:
        extra += ["--ef", "probeYaw", str(args.yaw)]
    atlas = capture(args.scene, args.output, extra)
    check(atlas, args.pitch, args.yaw)
    screenshot(args.output)
    floor = capture(args.scene, args.output, ["--ez", "floor", "true"])
    print("floor", floor)
