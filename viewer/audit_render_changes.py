"""Compare two base APKs and trace changed shader variants through packed scene tables."""
from pathlib import Path
import argparse
import json
import re
from zipfile import ZipFile


def audit(before, after, root):
    with ZipFile(before) as old, ZipFile(after) as new:
        files = set(old.namelist()) | set(new.namelist())
        changed = sorted(n for n in files if n.startswith(('assets/vk/', 'lib/'))
                         and (n not in old.NameToInfo or n not in new.NameToInfo
                              or old.read(n) != new.read(n)))
        variants = {Path(n).name.split('.')[0] for n in changed
                    if n.startswith('assets/vk/spirv/') and n.endswith('.spv')}
        scenes = {}
        for table in sorted(n for n in files if n.endswith('/draws.bin') and n.startswith('assets/vk/')):
            data = b'\0'.join(z.read(table) for z in (old,new) if table in z.NameToInfo)
            names = sorted(v for v in variants if v.encode() in data)
            scene = Path(table).parent.name
            info = root / scene / 'scene.json'
            families = {}
            if info.exists():
                for draw in json.loads(info.read_text()).get('draws', []):
                    family = draw.get('family') or 'graph'
                    for tex in (draw.get('textures') or {}).values():
                        if isinstance(tex,str) and re.fullmatch(r'Texture_\d+\.compiledtexture',tex):
                            families.setdefault(tex,set()).add(family)
            shared = {t: sorted(fs) for t,fs in families.items() if len(fs)>1 and
                      any(v.startswith(f+'_') for f in fs for v in names)}
            scenes[scene] = dict(variants=names, shared_texture_candidates=shared,
                                 local_manifest=info.exists())
        return dict(changed=changed, scenes=scenes)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('before')
    parser.add_argument('after')
    args = parser.parse_args()
    print(json.dumps(audit(args.before,args.after,Path(__file__).parent/'assets/scene'),indent=2))
