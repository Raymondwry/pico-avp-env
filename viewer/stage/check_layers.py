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
    # Camera space: positive Z is forward. Only front-facing probe rays.
    if abs(x) > max(z, abs(y)):
        return (4032 + coordinate(-z / x, 2016),
                (2016 if x < 0 else 0) + coordinate(-y / abs(x), 2016))
    if z >= abs(y):
        return coordinate(x / z, 4032), coordinate(-y / z, 4032)
    u, v = coordinate(x / abs(y), 1344), coordinate(z / y, 1344)
    if y < 0:
        return 6048 + u, 2016 + v
    # Packed ceiling quarters with a three-texel overlap.
    i, j = int(u >= 672), int(v >= 672)
    return (6048 + u + (j if i else 2) * 672 - (669 if i else 3),
            2016 + v + (2 if i else j) * 672 - (669 if j else 3))


def check(path, pitch, yaw=0.0):
    with Image.open(path) as source:
        if source.size != (4032, 4032):
            raise ValueError('Expected half-density 8064 square stereo atlas')
        image = source.convert('RGB')
    a = math.radians(pitch)
    b = math.radians(yaw)
    # Use nearest texels so a thin missing region cannot be averaged away.
    def point(i, j):
        x, v = (i - 420) / 530, (240 - j) / 530
        y = math.sin(a) + math.cos(a) * v
        z = math.cos(a) - math.sin(a) * v
        return project(x * math.cos(b) + z * math.sin(b), y,
                       -x * math.sin(b) + z * math.cos(b))

    views = []
    for eye in range(2):
        samples = []
        longest = 0
        for j in range(480):
            run = 0
            for i in range(840):
                u, v = point(i + .5, j + .5)
                c = image.getpixel((int(u / 2), int(v / 2) + 2016 * eye))
                samples.append(c)
                # Approximate post-gamma clear value. Report runs rather than
                # assuming a dark pixel or a uniform sky is a rendering error.
                if abs(c[0]-39) <= 4 and abs(c[1]-48) <= 4 and abs(c[2]-63) <= 4:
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
        print(output, 'longest horizontal run near night clear color', longest)
    if views[0].tobytes() == views[1].tobytes():
        raise ValueError('Identical eyes')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path)
    parser.add_argument('pitch', type=float)
    parser.add_argument('--yaw', type=float, default=0.0)
    args = parser.parse_args()
    if not -90 <= args.pitch <= 90:
        parser.error('pitch must lie in [-90, 90]')
    if not -180 <= args.yaw <= 180:
        parser.error('yaw must lie in [-180, 180]')
    check(args.image, args.pitch, args.yaw)
