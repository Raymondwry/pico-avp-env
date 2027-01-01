"""Inspect a --ez capture true --ef probePitch/--ef probeYaw stereo atlas on the host.

The source is a single PixelCopy of a presented frame, prior to Stage overlays.
Reproject through the same cube knots as HorizonStage. These diagnostic views
are half density, so use them for coverage and alignment, not optical acuity.
"""
import argparse
import math
from pathlib import Path

from PIL import Image


def coordinate(value, span):
    p = .5 + .5 * value * (1 - 13 / span)
    return (.75 * p + .5 * max(0, min(.5, p - .25))) * span


def project(x, y, z):
    # Probe space uses positive Z forward. Compare both Z faces before
    # selecting a side, including when a side view crosses the rear seam.
    if abs(x) > max(abs(z), abs(y)):
        return (4032 + coordinate(-z / x, 2016),
                (2016 if x < 0 else 0) + coordinate(-y / abs(x), 2016))
    if z < 0 and -z >= abs(y):
        return 6048 + coordinate(x / z, 2016), coordinate(y / z, 2016)
    if z >= abs(y):
        return coordinate(x / z, 4032), coordinate(-y / z, 4032)
    u, v = coordinate(x / abs(y), 1344), coordinate(z / y, 1344)
    if y < 0:
        return 6048 + u, 2016 + v
    # Packed ceiling quarters with a three-texel overlap.
    i, j = int(u >= 672), int(v >= 672)
    return (6048 + u + (j if i else 2) * 672 - (669 if i else 3),
            2016 + v + (2 if i else j) * 672 - (669 if j else 3))


def base_point(x, y, z, origin):
    """Intersect a ray from a physical probe eye with the six Stage planes."""
    axis = max(range(3), key=lambda k: abs((x, y, z)[k]) /
               (18 - math.copysign(1, (x, y, z)[k]) * origin[k]))
    direction = (x, y, z)[axis]
    distance = (math.copysign(18, direction) - origin[axis]) / direction
    u, v, w = ((origin[k] + d * distance) / 18 for k, d in enumerate((x, y, z)))
    if axis == 0:
        face, col, row = (0, -w, -v) if x > 0 else (1, w, -v)
    elif axis == 1:
        face, col, row = (2, u, w) if y > 0 else (3, u, -w)
    else:
        face, col, row = (4, u, -v) if z > 0 else (5, -u, -v)
    return (1728 * (face % 3) + coordinate(col, 1728),
            1728 * (face // 3) + coordinate(row, 1728))


def active_slot(image):
    """Both eyes must use one and the same slot in the same video frame."""
    slots = []
    for eye in range(2):
        centers = [image.getpixel((3024, eye * 1728 + slot * 864 + 432))[3]
                   for slot in range(2)]
        if sorted(centers) != [0, 255]:
            raise ValueError(f'Invalid gaze plane coverage {centers}')
        slots.append(centers.index(255))
    if slots[0] != slots[1]:
        raise ValueError('Different gaze planes in left and right eye')
    return slots[0]


def check(path, pitch, yaw=0.0, lean=0.0, drop=0.0, origin_y=0.0):
    with Image.open(path) as source:
        independent = source.size == (3456, 3456)
        if not independent and source.size != (4032, 4032):
            raise ValueError('Expected a half-density stereo atlas')
        image = source.convert('RGBA')
        slot = active_slot(image) if independent else None
    a = math.radians(pitch)
    b = math.radians(yaw)
    head = (lean * math.sin(b), origin_y - drop, .256 + lean * math.cos(b))
    clear = (39, 48, 63) if 'Night' in path.stem else (27, 35, 47)
    # Use nearest texels so a thin missing region cannot be averaged away.
    def point(i, j, eye):
        x, v = (i - 420) / 530, (240 - j) / 530
        y = math.sin(a) + math.cos(a) * v
        z = math.cos(a) - math.sin(a) * v
        ray = (x * math.cos(b) + z * math.sin(b), y, -x * math.sin(b) + z * math.cos(b))
        if not independent:
            col, row = project(*ray)
            base = image.getpixel((int(col / 2), int(row / 2) + 2016 * eye))[:3]
            return base, base
        delta = (eye - .5) * .064
        origin = (head[0] + delta * math.cos(b), head[1], head[2] - delta * math.sin(b))
        col, row = base_point(*ray, origin)
        base = image.getpixel((int(col / 2), int(row / 2) + 1728 * eye))[:3]
        # Fixed-angle probes anchor the plane at the head center. PixelCopy
        # exports straight alpha. This previews the geometry before Stage.
        half = 12 * 1344 / 4019
        s, t = (12 * x + delta) / half, -12 * v / half
        if abs(s) >= 1 or abs(t) >= 1:
            return base, base
        hd = image.getpixel((3024 + math.floor(420 * s),
                             1728 * eye + 864 * slot + 432 + math.floor(420 * t)))
        return base, tuple(round(lo + (hi - lo) * hd[3] / 255) for lo, hi in zip(base, hd))

    views = []
    for eye in range(2):
        samples = []
        longest = 0
        for j in range(480):
            run = 0
            for i in range(840):
                base, c = point(i + .5, j + .5, eye)
                samples.append(c)
                # A valid HD plane can hide a missing strip in the base.
                if all(abs(v - target) <= 1 for v, target in zip(base, clear)):
                    run += 1
                    longest = max(longest, run)
                else:
                    run = 0
        view = Image.new('RGB', (840, 480))
        view.putdata(samples)
        if all(lo == hi for lo, hi in view.getextrema()):
            raise ValueError('Blank eye')
        views.append(view)
        output = path.with_name(f'{path.stem}-eye{eye}.png')
        view.save(output)
        print(output, 'longest base run near clear color', longest)
    if views[0].tobytes() == views[1].tobytes():
        raise ValueError('Identical eyes')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path)
    parser.add_argument('pitch', type=float)
    parser.add_argument('--yaw', type=float, default=0.0)
    parser.add_argument('--lean', type=float, default=0.0)
    parser.add_argument('--drop', type=float, default=0.0)
    parser.add_argument('--origin-y', type=float, default=0.0)
    args = parser.parse_args()
    if not -90 <= args.pitch <= 90:
        parser.error('pitch must lie in [-90, 90]')
    if not -180 <= args.yaw <= 180:
        parser.error('yaw must lie in [-180, 180]')
    check(args.image, args.pitch, args.yaw, args.lean, args.drop, args.origin_y)
