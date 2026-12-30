import re,json,glob,subprocess
from pathlib import Path
lib=glob.glob('/Library/Developer/CoreSimulator/Volumes/xrOS_22N580/Library/Developer/CoreSimulator/Profiles/Runtimes/*/Contents/Resources/RuntimeRoot/System/Library/PrivateFrameworks/SystemEnvironments.framework/default.metallib')[0]
ir=Path('ark.ll').read_text()
materials=json.load(open('../materials.json'))
out=Path('variants16');out.mkdir(exist_ok=True)
def variant(family,flags,label):
 args=[]
 # With no emissive layers, screen illumination is the only color source.
 if (flags.get('isEnabled_sv') == 'true' and
     all(flags.get(f'emissive_layer{i}IsEnabled') == 'false' for i in (1, 2))):
  flags={'runtimeEnabled_sv':'true', **flags}
 stages=[ir.split('-- '+family+'_'+stage+':')[1].split('-- ark_')[0] for stage in ['Vertex','Fragment']]
 fc={name:(idx,kind) for name,idx,kind in re.findall(r'@_Z\d+(\w+)\.MTL_FC_INIT_(\d+)_([bi]) =',''.join(stages))}
 for name,value in sorted(flags.items()):
  if name in fc:
   i,t=fc[name]
   # The translated water loop increments before comparing for equality.
   # No supersampling means one texture sample, not a uint32 wraparound.
   if name.startswith('water_normal') and name.endswith('SupersampleCount'):
    value=max(1,int(value))
   args+=['--constant',i+':'+('int' if t=='i' else 'bool')+':'+str(value)]
 # Undefined timeOfDay_ternary is 0 on Metal and keeps the timeOfDay uniform live.
 # Leaving it unset baked the night weights into the translated shader.
 if 'timeOfDay_ternary' in fc and 'timeOfDay_ternary' not in flags:
  args+=['--constant', fc['timeOfDay_ternary'][0]+':int:0']
 desc=Path('native15')/(family+'.json')
 if desc.exists():args+=['--vertex-descriptor',desc]
 r=subprocess.run(['m2v/target/debug/metal2vulkan',lib,out/(label+'.spv'),'--profile','pico-profile.json','--function',family+'_Vertex','--fragment',family+'_Fragment',*args,'--color-format','0:BGRA8Unorm','--depth-format','Depth32Float','--emit-meta',out/(label+'.meta.json')],capture_output=True,text=True)
 (out/(label+'.log')).write_text(r.stdout+r.stderr)
 return r.returncode
 print(label,len(args)//2,r.returncode,r.stderr[-220:] if r.returncode else str(json.load(open(out/(label+'.meta.json')))['layout'])[:230],flush=True)
if __name__=='__main__':
 for i in range(3):variant('ark_base',dict(materials['Moose']['materials']['Material_9.compiledmaterial']['flags'],timeOfDay_ternary=i),'moon'+str(i))
