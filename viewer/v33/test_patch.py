from pathlib import Path
import json,zipfile,struct
with zipfile.ZipFile('v33/updated.apk') as apk:
    graphs=list(Path('assets/vk/graphs').glob('*/*/graph.json'))
    assert len(graphs)==48
    for p in graphs:
        meta=json.loads(p.read_text())
        assert len(meta['textures'])<=20
        for stage in ('vert','frag'):
            f=p.with_name('graph.'+stage+'.spv')
            assert apk.read(str(f))==f.read_bytes()
    for p in Path('v32/stage/assets/patch').glob('*/mesh/*.bin'):
        name=str(p.relative_to('v32/stage/assets'))
        assert name.encode() in apk.read('assets/vk/'+p.parents[1].name+'/draws.bin')
        data=apk.read('assets/'+name)
        n,t=struct.unpack_from('<II',data)
        off=8+n*32+t*2
        assert data[off:off+4]==b'HZMX'
        count,=struct.unpack_from('<I',data,off+4)
        off+=8
        for _ in range(count):
            size,=struct.unpack_from('<H',data,off)
            key=data[off+2:off+2+size]
            off+=size+2
            length,=struct.unpack_from('<I',data,off)
            if key.startswith(b'vertexUV'):assert length==n*8
            off+=4+length
        assert off==len(data)
print('Graph binaries and staged mesh streams passed')
