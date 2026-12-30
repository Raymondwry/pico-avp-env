from unpack import *
import json,plistlib,collections,os
names=json.loads(Path('names.json').read_text())
root=Path('Library');root.mkdir(exist_ok=True)
lines=['# visionOS 环境资源','', '名称参考 [The Apple Wiki](https://theapplewiki.com/wiki/Com.apple.MobileAsset.SystemEnvironmentAsset)。每个目录中的 Original 指向原包内容，RealityKit 包含解压后的编译资源。','', '| 名称 | 代号 | 来源 | 网格 | 纹理 | 音频 |','|---|---|---|---:|---:|---:|']
for folder in sorted([*Path('environments').glob('*.asset'),*(f for f in Path('additional').iterdir() if f.is_dir())]):
 key=plistlib.loads((folder/'Info.plist').read_bytes())['MobileAssetProperties']['EnvironmentKey']
 name=names[key];out=root/name;out.mkdir(exist_ok=True)
 link=out/'Original'
 if not link.exists():link.symlink_to(os.path.relpath(folder/'AssetData',out))
 p=next(link.glob('*.reality'));counts=collections.Counter()
 with zipfile.ZipFile(p) as z:
  for f in z.infolist():
   if f.is_dir():continue
   dest=out/'RealityKit'/f.filename
   assert (out/'RealityKit').resolve() in dest.resolve().parents
   dest.parent.mkdir(parents=True,exist_ok=True)
   data=read(z,f);dest.write_bytes(data);counts[dest.suffix]+=1
   if dest.suffix=='.compiledtexture':
    i=data.find(b'\xabKTX 11\xbb\r\n\x1a\n')
    if i>=0:
     j=i+64+struct.unpack_from('<I',data,i+60)[0]
     faces,levels=struct.unpack_from('<II',data,i+52)
     for level in range(max(1,levels)):
      n=struct.unpack_from('<I',data,j)[0];j+=4+((n+3)//4*4)*faces
     if j<=len(data):
      (out/'KTX').mkdir(exist_ok=True);(out/'KTX'/(dest.stem+'.ktx')).write_bytes(data[i:j])
 src='Pision' if folder.suffix=='.asset' else 'Apple CDN'
 row=f"| [{name}]({name.replace(' ','%20')}/) | {key} | {src} | {counts['.compiledmesh']} | {counts['.compiledtexture']} | {len(list(link.rglob('*.flac')))} |"
 print(row,flush=True);lines.append(row)
assert len(lines)==22
(root/'README.md').write_text('\n'.join(lines))
