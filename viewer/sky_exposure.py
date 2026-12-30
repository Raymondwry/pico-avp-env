"""Apply the terrain's linear adaptation to unscaled cubemap skies before sRGB encoding."""
import json, re, subprocess, statistics
from pathlib import Path
root=Path(__file__).resolve().parent
def adapted(source,dest,gain):
    text=subprocess.check_output(['spirv-dis',source],text=True)
    outputs=set(re.findall(r'(%\w+) = OpVariable \S+ Output',text))
    target,=outputs.intersection(re.findall(r'OpDecorate (%\w+) Location 0$',text,re.M))
    pos=re.search(r'^\s*%\w+ = OpFunction ',text,re.M).start()
    text=text[:pos]+f"""
%exposure = OpConstant %float {gain}
%unity = OpConstant %float 1
%linearScale = OpConstantComposite %v4float %exposure %exposure %exposure %unity
"""+text[pos:]
    text,n=re.subn(r'OpStore '+target+r' (%\w+)',r'%adapted = OpFMul %v4float \1 %linearScale\nOpStore '+target+' %adapted',text)
    assert n==1
    dest.parent.mkdir(parents=True,exist_ok=True)
    subprocess.run(['spirv-as','--target-env','spv1.5','-o',dest],input=text,text=True,check=True)
    subprocess.run(['spirv-val','--target-env','vulkan1.2',dest],check=True)

def composite_gain(key, draw, gains):
    textures = draw.get('textures') or {}
    if not (draw.get('family') or '').startswith('ark_skydome') or 'emissiveCubemap' not in textures:
        return None
    if draw.get('flags', {}).get('EnableADRSupport') != 'true':
        return None
    ids = [re.fullmatch(r'Texture_(\d+)\.compiledtexture', textures.get(f'skydome_textureLayer{i}_static', '')) for i in (1, 2)]
    if not all(ids):
        return None
    pair = f'{key}/{ids[0][1]}/{ids[1][1]}'
    if pair not in gains:
        return None
    terrain = [v for n,v in gains.items() if n.startswith(key + '/') and n != pair]
    return statistics.median(terrain) if terrain else gains[pair]

def build():
    gains=json.loads((root/'night_exposure.json').read_text())
    display=json.loads((root/'display_gain.json').read_text())
    for path in (root/'assets/scene').glob('*/scene.json'):
        key=path.parent.name
        draws=json.loads(path.read_text()).get('draws') or []
        for draw in draws:
            gain = composite_gain(key, draw, gains)
            if gain is not None:
                file = draw['variant'] + '.frag.spv'
                adapted(root/'assets/vk/spirv'/file, root/'assets/vk'/key/'night'/file, gain * display.get(key, 1.))
        if any(d.get('family')=='ark_waterPlane' for d in draws):continue
        values=[v for k,v in gains.items() if k.startswith(key+'/')]
        if not values or not any(d.get('flags',{}).get('EnableADRSupport')=='true' for d in draws):continue
        gain=statistics.median(values)*display.get(key,1)
        gain*=json.loads((root/"sky_limits.json").read_text()).get(key,1.)
        for name in sorted({d['variant'] for d in draws if (d.get('family') or '').startswith('ark_skydome') and 'emissiveCubemap' in d['textures'] and 'skydome_textureLayer2_static' not in d['textures']}):
            file=name+'.frag.spv'
            print(key,name,gain)
            adapted(root/'assets/vk/spirv'/file,root/'assets/vk'/key/'night'/file,gain)
if __name__=='__main__':build()
