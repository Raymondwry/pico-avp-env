"""Make a conservative offline test profile from Android vkjson and an AIR vertex input probe."""
import json, re, collections
from pathlib import Path
root=Path(__file__).resolve().parent
def write(name,data):
 (root/name).write_text(json.dumps(data,indent=2))
d=json.loads((root/'pico-vk.json').read_text())['devices'][0]
p=d['properties']
v=int(p['apiVersion'])
version=f'{v>>22}.{(v>>12)&1023}.{v&4095}'
features={'VkPhysicalDeviceFeatures':d['features']}
for i in (12,13,14):
 if f'core{i}' in d: features[f'VkPhysicalDeviceVulkan{i}Features']=d[f'core{i}']['features']
features={k:{n:bool(x) for n,x in f.items()} for k,f in features.items()}
assert features['VkPhysicalDeviceFeatures']['shaderInt64'] and features['VkPhysicalDeviceVulkan12Features']['bufferDeviceAddress']
def numeric(x):
 if isinstance(x,str) and x.startswith("0x"):return int(x,16)
 if isinstance(x,list):return list(map(numeric,x))
 if isinstance(x,dict):return {k:numeric(v) for k,v in x.items()}
 return int(x) if isinstance(x,float) and x.is_integer() else x
device={'features':features,'extensions':{e['extensionName']:int(e['specVersion']) for e in d['extensions']},'properties':{'VkPhysicalDeviceProperties':numeric({k:p[k] for k in ['deviceName','vendorID','deviceID','apiVersion','driverVersion','limits']})}}
for k,v0 in device["properties"]["VkPhysicalDeviceProperties"]["limits"].items():
 if k in ("strictLines","standardSampleLocations","timestampComputeAndGraphics"):device["properties"]["VkPhysicalDeviceProperties"]["limits"][k]=bool(v0)
 if k.endswith("SampleCounts"):device["properties"]["VkPhysicalDeviceProperties"]["limits"][k]=[f"VK_SAMPLE_COUNT_{1<<i}_BIT" for i in range(7) if v0&(1<<i)]
device["formats"]={"VK_FORMAT_"+name:{"VkFormatProperties":{"bufferFeatures":["VK_FORMAT_FEATURE_VERTEX_BUFFER_BIT"]}} for code,name in [(100,"R32_SFLOAT"),(103,"R32G32_SFLOAT"),(106,"R32G32B32_SFLOAT"),(109,"R32G32B32A32_SFLOAT")] if int(dict(d["formats"])[code]["bufferFeatures"]) & 64}
for code,name,flag,bit in [(44,"B8G8R8A8_UNORM","COLOR_ATTACHMENT",128),(126,"D32_SFLOAT","DEPTH_STENCIL_ATTACHMENT",512)]:
 if int(dict(d["formats"])[code]["optimalTilingFeatures"]) & bit:device["formats"]["VK_FORMAT_"+name]={"VkFormatProperties":{"optimalTilingFeatures":["VK_FORMAT_FEATURE_"+flag+"_BIT"]}}
sg=d["core11"]["properties"]
device["properties"]["VkPhysicalDeviceVulkan11Properties"]={"subgroupSize":int(sg["subgroupSize"]),"subgroupSupportedStages":["VK_SHADER_STAGE_"+stage+"_BIT" for bit,stage in [(16,"FRAGMENT"),(32,"COMPUTE")] if int(sg["subgroupSupportedStages"]) & bit],"subgroupSupportedOperations":["VK_SUBGROUP_FEATURE_"+op+"_BIT" for i,op in enumerate("BASIC VOTE ARITHMETIC BALLOT SHUFFLE SHUFFLE_RELATIVE CLUSTERED QUAD".split()) if int(sg["subgroupSupportedOperations"]) & (1<<i)]}
if (root/"quad15.txt").read_text().strip()=="shaderQuadControl=1" and "VK_KHR_shader_quad_control" in device["extensions"]:features["VkPhysicalDeviceShaderQuadControlFeaturesKHR"]={"shaderQuadControl":True}
if "VK_KHR_shader_maximal_reconvergence" in device["extensions"]:features["VkPhysicalDeviceShaderMaximalReconvergenceFeaturesKHR"]={"shaderMaximalReconvergence":True}
write('pico-profile.json',{'capabilities':{'device':device},'profiles':{'VP_HORIZON_PICO':{'version':1,'api-version':version,'label':p['deviceName'],'capabilities':['device']}}})
ir=(root/'ark.ll').read_text()
vertex=ir.split('-- ark_base_Vertex:')[1].split('-- ark_base_Fragment:')[0]
attrs={};offset=0
for line in vertex.splitlines():
 if '!"air.vertex_input"' not in line:continue
 slot,dim=re.search(r'location_index", i32 (\d+).*arg_type_name", !"float(\d)"',line).groups()
 attrs[slot]=dict(format='Float'+dim,offset=offset,buffer_index=30)
 offset+=int(dim)*4
assert len(attrs)==8
write('ark-base-vertex.json',dict(layouts={'30':dict(stride=offset,step_function='PerVertex',step_rate=1)},attributes=attrs))
by_family=collections.Counter()
for f in (root.parent.parent/'export/Library').glob('*/RealityKit/assets/Material_*.compiledmaterial'):
 m=re.search(rb'(ark_\w+)\.rematerialdefinition',f.read_bytes())
 if m:by_family[m[1].decode()]+=1
write('ark-families.json',dict(by_family.most_common()))
print(p['deviceName'],version,offset,by_family.most_common(4))
