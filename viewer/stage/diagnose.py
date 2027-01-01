"""Capture Stage diagnostic views and report coverage gaps on the host.

Uses the installed Horizon Stage package. Does not change rendering quality
settings. Atlas captures are reprojected with check_layers.py.
"""
import argparse
import re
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


def capture(path, output, extra, profile=False):
    adb("shell", "am", "force-stop", PACKAGE)
    adb("shell", "input", "keyevent", "KEYCODE_WAKEUP")
    time.sleep(0.4)
    adb("shell", "am", "start", "-W", "-n", ACTIVITY, "--es", "path", path,
        "--ez", "capture", "true", *extra)
    pid = adb("shell", "pidof", PACKAGE)
    if not pid.isdigit():
        raise RuntimeError("Stage process not running")
    deadline = time.time() + 50
    atlas = None
    layers = "diagnose" in extra
    ready = not layers
    timings = []
    while time.time() < deadline:
        adb("shell", "input", "keyevent", "KEYCODE_WAKEUP")
        log = adb("logcat", "-d", "--pid=" + pid, "-s", "HorizonStage:I", "Horizon:I", "AndroidRuntime:E")
        timings = re.findall(r"Stage GPU frame=.*", log)
        for line in log.splitlines():
            if "capture ready " in line:
                atlas = line.rsplit("capture ready ", 1)[-1].strip()
            if "diag layers ready" in line:
                ready = True
            if "stage failure" in line or "FATAL EXCEPTION" in line:
                raise RuntimeError(line)
        if atlas and ready and (not profile or len(timings) >= 8):
            break
        time.sleep(0.6)
    if profile:
        print(*timings, sep="\n")
        if len(timings) < 8:
            raise RuntimeError("insufficient GPU timestamp samples")
    if not atlas or not ready:
        raise RuntimeError("capture or layer export timed out")
    image = output / atlas
    adb("pull", wait_file(atlas), str(image))
    print("pulled", image)
    if layers:
        for name in LAYERS:
            if "layer ready " + name not in log:
                raise RuntimeError(f"no fresh layer: {name}")
            adb("pull", wait_file(name, 4), str(output / name))
            if name.startswith("depth-"):
                raw = Path(name).with_suffix(".bin").name
                adb("pull", wait_file(raw, 4), str(output / raw))
    return image


def screenshot(output):
    dest = output / "system.png"
    try:
        raw = subprocess.check_output([str(ADB), "exec-out", "screencap", "-p"], timeout=15)
        if not raw.startswith(b"\x89PNG\r\n\x1a\n"):
            print("system screenshot unavailable:", raw[:160].decode(errors="replace").strip())
            return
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
    parser.add_argument("--lean", type=float, default=0, help="forward head translation in metres")
    parser.add_argument("--drop", type=float, default=0, help="downward head translation in metres")
    parser.add_argument("--origin-y", type=float, default=0, help="physical origin relative to cube centre in metres")
    parser.add_argument("--profile", action="store_true", help="time 240 frames without depth readback")
    parser.add_argument("--reuse-static", action="store_true", help="probe static HD color/depth reuse")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    extra = ["--ef", "probePitch", str(args.pitch), "--ez",
             "gpuProfile" if args.profile else "diagnose", "true"]
    if args.reuse_static:
        extra += ["--ez", "reuseStatic", "true"]
    if args.yaw:
        extra += ["--ef", "probeYaw", str(args.yaw)]
    extra += ["--ef", "probeLean", str(args.lean), "--ef", "probeDrop", str(args.drop),
              "--ef", "probeOriginY", str(args.origin_y)]
    atlas = capture(args.scene, args.output, extra, args.profile)
    check(atlas, args.pitch, args.yaw, args.lean, args.drop, args.origin_y)
    if not args.profile:
        screenshot(args.output)
        floor = capture(args.scene, args.output, ["--ez", "floor", "true"])
        print("floor", floor)
