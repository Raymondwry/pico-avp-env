"""Limit sky adaptation using fixed-pose probe frames, before headset optics."""
import json,plistlib,statistics
from pathlib import Path
from PIL import Image
names=json.load(open('../export/names.json'))
limits={}
for p in Path('v34/meter').glob('*-Night.png'):
    key=p.stem.split('-')[0]
    config=plistlib.loads((Path('../export/Library')/names[key]/'Original/Config.plist').read_bytes())
    frame=Image.open(p).convert('RGB')
    def linear(c):
        x=c/255.
        return x/12.92 if x<=.04045 else ((x+.055)/1.055)**2.4
    sky=frame.crop((0,0,frame.width,frame.height//6))
    y=statistics.median(.2126*linear(r)+.7152*linear(g)+.0722*linear(b) for r,g,b in sky.getdata())
    # Heuristic upper bound for diffuse sky relative to scene ambient.
    limits[key]=min(1.,3*config['iblData']['night']['ambient']/max(y,1e-6))
Path('sky_limits.json').write_text(json.dumps(limits,indent=2))
