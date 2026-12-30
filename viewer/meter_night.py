"""Meter captured stereo night frames for offline linear ADR exposure."""
from pathlib import Path
import sys, json
sys.path.insert(0, 'imgtools')
from PIL import Image

def gain(image):
    pixels = sorted(image.convert('L').resize((320, 300)).getdata())
    mid, high = (pixels[int(q*len(pixels))] for q in (.90, .99))
    if mid < 8:  # blank or missing input is not an exposure problem
        return 1.
    def linear(v):
        return ((v/255 + .055)/1.055)**2.4 if v > 10 else v/3294.6
    return max(1., min(3., linear(50)/linear(mid), linear(180)/linear(high)))

if __name__ == '__main__':
    print(json.dumps({p.stem.split('-')[0]:gain(Image.open(p))
                      for p in map(Path,sys.argv[1:])},indent=2))
