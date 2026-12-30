from variants16 import *
from collections import Counter
import hashlib

def fix_water_samples(path):
 # Some translated AIR i16 initializers remain zero even with a positive FC.
 # Match only the post-increment texture accumulation loop and its divisor.
 text=subprocess.check_output(['spirv-dis',path],text=True)
 loop=re.compile(
  r'(?P<inc>%\d+) = OpIAdd %uint %\d+ %uint_1\n'
  r'\s*(?P<cmp>%\d+) = OpIEqual %bool (?P=inc) %uint_0\n'
  r'\s*OpStore %\d+ (?P=inc)\n\s*OpStore %\d+ %\d+\n'
  r'\s*OpSelectionMerge %\d+ None\n\s*OpBranchConditional (?P=cmp) (?P<yes>%\d+) %\d+\n'
  r'\s*(?P=yes) = OpLabel\n\s*OpBranch (?P<exit>%\d+)\n'
  r'(?:[^\n]*\n){1,10}?\s*(?P=exit) = OpLabel\n'
  r'\s*%\d+ = OpConvertSToF %float %uint_0\b')
 fixed,count=loop.subn(lambda m:m[0].replace('%uint_0','%uint_1'),text)
 if re.search(r'(%\d+) = OpIAdd %uint %\d+ %uint_1\n\s*%\d+ = OpIEqual %bool \1 %uint_0\b',fixed):
  raise ValueError(f'Unresolved zero-trip water loop: {path}')
 if count:
  subprocess.run(['spirv-as','--target-env','vulkan1.4','--preserve-numeric-ids','-o',path,'-'],input=fixed,text=True,check=True)

names=json.load(open('../../export/names.json'))
results={};index={}
for key,d in materials.items():
 for mat,v in d.get('materials',{}).items():
  b=(Path('../../export/Library')/names[key]/'RealityKit/assets'/mat).read_bytes()
  match=re.search(rb'(ark_[A-Za-z0-9]+)\w*\.rematerialdefinition',b)
  if not match:continue
  family=match[1].decode()
  flags=v['flags'].copy()
  adapt=flags.get('DisableTriangleMerging')=='true'
  if adapt:flags['DisableTriangleMerging']='false'
  label=family+'_'+hashlib.sha256(json.dumps(flags,sort_keys=True).encode()).hexdigest()[:12]
  definition=match[0].split(b'.')[0].decode()
  index[key+'/'+mat]=dict(label=label,adapt=adapt,definition=definition)
  if label in results:continue
  rc=variant(family,flags,label)
  info=dict(rc=rc,flags=flags)
  if not rc:
   for stage in ['vert','frag']:
    f=out/(label+'.'+stage+'.spv')
    if stage=='frag' and family in ('ark_waterPlane','ark_waterBlend'):
     fix_water_samples(f)
    subprocess.run(['spirv-val','--target-env','vulkan1.4',f],check=True)
    ir0=subprocess.check_output(['spirv-dis',f],text=True)
    info[stage]=ir0.count('OpImageSample')
  results[label]=info
failed=[name for name,info in results.items() if info['rc']]
if failed:
 raise SystemExit('Shader translation failed: '+', '.join(failed))
(out/'index.json').write_text(json.dumps(dict(index=index,results=results),indent=2))
print(len(index),len(results),Counter((r['rc'],bool(r.get('frag'))) for r in results.values()),sum(x['adapt'] for x in index.values()))
