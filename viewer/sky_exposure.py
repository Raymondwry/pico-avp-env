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

def build():
    gains=json.loads((root/'night_exposure.json').read_text())
    display=json.loads((root/'display_gain.json').read_text())
    for path in (root/'assets/scene').glob('*/scene.json'):
        key=path.parent.name
        draws=json.loads(path.read_text()).get('draws') or []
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
