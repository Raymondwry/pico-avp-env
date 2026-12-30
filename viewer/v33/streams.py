import json,struct,scene,vk_pack as v
from pathlib import Path
from functools import lru_cache
stage=Path('v32/stage/assets')
library=Path('../export')
names=json.loads((library/'names.json').read_text())
@lru_cache(None)
def sources(variant,family):
    return set(v.attr_sources(json.loads((v.VARIANTS/(variant+'.meta.json')).read_text()),family))
for key,title in names.items():
    folder=v.SCENE/key
    paths={}
    for d in json.loads((folder/'scene.json').read_text())['draws']:
        if not d.get('variant'):continue
        needed=sources(d['variant'],d['family']) & {7,9,10,11}
        if needed: paths.setdefault(d['file'],set()).update(needed)
    if not paths:continue
    cache={}
    patched=[]
    for rel,needed in paths.items():
        data=(folder/rel).read_bytes()
        missing=['vertexUV'+str({7:1,9:2,10:3,11:4}[k]) for k in sorted(needed)]
        missing=[n for n in missing if n.encode() not in data]
        if not missing:continue
        mid,part=map(int,Path(rel).stem.split('_'))
        if mid not in cache:cache[mid]=scene.mesh_parts(library/'Library'/title/'RealityKit/assets'/f'Mesh_{mid}.compiledmesh')
        m=cache[mid][part]
        extra={n:m['extras'][n] for n in missing if n in m['extras']}
        if not extra:continue
        n,i=struct.unpack_from('<II',data)
        assert data[8:8+n*12]==m['positions']
        off=8+n*32+i*2
        if len(data)==off:data+=b'HZMX'+bytes(4)
        assert data[off:off+4]==b'HZMX'
        count=struct.unpack_from('<I',data,off+4)[0]
        data=data[:off+4]+struct.pack('<I',count+len(extra))+data[off+8:]
        for name,raw in extra.items():
            data+=struct.pack('<H',len(name))+name.encode()+struct.pack('<I',len(raw))+raw
        dest=stage/'patch'/key/rel
        dest.parent.mkdir(exist_ok=True,parents=True)
        dest.write_bytes(data)
        patched.append(rel)
    if not patched:continue
    print(key,len(patched))
    v.pack_scene(key,json.load(open('night_exposure.json')))
    data=(v.OUT/key/'draws.bin').read_bytes()
    for rel in patched:data=data.replace(f'scene/{key}/{rel}'.encode(),f'patch/{key}/{rel}'.encode())
    dest=stage/'vk'/key/'draws.bin'
    dest.parent.mkdir(exist_ok=True,parents=True)
    dest.write_bytes(data)
