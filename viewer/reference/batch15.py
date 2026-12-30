from prepare_m2v import *
import subprocess,glob
lib=glob.glob('/Library/Developer/CoreSimulator/Volumes/xrOS_22N580/Library/Developer/CoreSimulator/Profiles/Runtimes/*/Contents/Resources/RuntimeRoot/System/Library/PrivateFrameworks/SystemEnvironments.framework/default.metallib')[0]
out=root/'native15';out.mkdir(exist_ok=True)
for frag in re.findall(r'-- (ark_\w+)_Fragment:',ir):
 vert={'ark_wireframe':'ark_base','ark_blend_cutout':'ark_blend'}.get(frag,frag)
 vertex=ir.split('-- '+vert+'_Vertex:')[1].split('-- ark_')[0]
 attrs={};offset=0
 for slot,dim in re.findall(r'air.vertex_input".*?location_index", i32 (\d+).*?arg_type_name", !"float(\d)"',vertex):
  attrs[slot]=dict(format='Float'+dim,offset=offset,buffer_index=30);offset+=4*int(dim)
 args=[]
 if attrs:
  write('native15/'+vert+'.json',dict(layouts={'30':dict(stride=offset,step_function='PerVertex',step_rate=1)},attributes=attrs))
  args=['--vertex-descriptor',out/(vert+'.json')]
 r=subprocess.run(['m2v/target/debug/metal2vulkan',lib,out/(frag+'.spv'),'--profile','pico-profile.json','--function',vert+'_Vertex','--fragment',frag+'_Fragment',*args,'--color-format','0:BGRA8Unorm','--depth-format','Depth32Float','--emit-meta',out/(frag+'.meta.json')],capture_output=True,text=True)
 (out/(frag+'.log')).write_text(r.stdout+r.stderr)
 print(frag,r.returncode,r.stderr[-140:] if r.returncode else 'OK')
