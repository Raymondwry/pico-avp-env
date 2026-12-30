import json,re,subprocess,tempfile
from pathlib import Path
data=json.loads(Path('materials.json').read_text())
from materials import modern
from graph_compile import Compiler, literal
def test_graph_inputs():
 nodes={'x':2.,'y':3.,'z':4.,'index':3,'min':'ND_MTL_min3_float','pow':'ND_MTL_powr_half',
        'direction':'ND_realitykit_viewdirection_vector3','convert':'ND_convert_vector3_vector4',
        'geom':'ND_realitykit_geometrymodifier_2_0_vertexshader','uv':'ND_texcoord_vector4'}
 edges=[('min',p,p) for p in 'xyz']+[('pow',p,p) for p in 'xy']
 edges.extend([('convert','in','direction'),('geom','uv3','convert'),('uv','index','index')])
 graph={'nodes':[{'name':key,'data':{'value':value}} for key,value in nodes.items()],
        'edges':[{'from':{'attachment':src,'name':'out'},'to':{'attachment':dst,'name':port}}
                 for dst,port,src in edges]}
 compiler=Compiler(graph)
 x,y,z=[compiler.eval_node(key)[0] for key in 'xyz']
 compiler.eval_node('min')
 assert f'min(min({x}, {y}), {z})' in compiler.lines[-1]
 compiler.eval_node('pow')
 assert f'pow(max({x}, float(0.0)), {y})' in compiler.lines[-1]
 compiler.eval_node('uv')
 assert 'normalize(u_camera - v_world)' in compiler.lines[-1]
 graph['edges']=[e for e in graph['edges'] if e['to']['attachment']!='geom']
 compiler=Compiler(graph)
 compiler.eval_node('uv')
 assert 'v_uv3' in compiler.lines[-1]
test_graph_inputs()
assert modern(b'V$1.iceEmissiveADRScalea7[0.001882f, 0.002275f, 0.002871f, 1.000000f, displayp3]',[])[1] == {
 'iceEmissiveADRScale':[0.001882,0.002275,0.002871,1.0]}
assert literal([15360, 14336, 48128], 'half3') == 'vec3(1.0, 0.5, -1.0)'
assert literal([15360, 14336], 'float2') == 'vec2(15360.0, 14336.0)'
assert modern(b'O$1.SunDirectionX[0.000f, 0.000f, -1.00f]',[])[1] == {'SunDirection':[0,0,-1]}
old=[a for d in data.values() if not d['graphs'] for a in d['materials'].values()]
assert len(old)==302
assert [sum(len(a[k]) for a in old) for k in ('params','flags','textures')]==[6758,19142,1545]
for key,counts in [('Ibis',[10631,13248]),('Jellyfish',[8928,10655])]:
 graphs=data[key]['graphs']
 assert len(graphs)==24 and [sum(g[x] for g in graphs.values()) for x in ('nodes','edges')]==counts
assert sum(g.get('enabled',False) for g in data['Ibis']['graphs'].values())==13
java=Path('SourceMaterials.java').read_text()
assert java.count('return new float[]')==86
glsl=re.search(r'GLSL=(".*");',java)[1]
src=Path('Desert.java').read_text().split('v.shader(GL_FRAGMENT_SHADER,')[1].split('"));')[0]+'"'
shader=''.join(json.loads(s) for s in re.findall(r'"[^"]*"',src.replace('SourceMaterials.GLSL',glsl)))
with tempfile.NamedTemporaryFile(suffix='.frag',mode='w') as f:
 f.write(shader);f.flush()
 subprocess.run(['glslangValidator',f.name],check=True)
print('material totals, graph counts, ADR bindings and GLSL ES compilation passed')
src=Path('detail/ViewXR.java').read_text().split('shader(GL_FRAGMENT_SHADER,')[1].split('"));')[0]+'"'
shader=''.join(json.loads(s) for s in re.findall(r'"[^"]*"',src))
with tempfile.NamedTemporaryFile(suffix='.frag',mode='w') as f:
 f.write(shader);f.flush()
 subprocess.run(['glslangValidator',f.name],check=True)
for key,values in re.findall(r'case "(\w+)(?:Day|Night)":return new float\[\]\{(.*?)\}',Path('SurfaceData.java').read_text()):
 vals=values.split(',')
 assert len(vals)==32
 for index in vals[:3]+vals[-1:]:
  assert Path('assets/geo',key,index[:-1]+'.ktx').is_file()
print('Water GLSL and texture bindings passed')
audit=json.loads(Path('surface-audit.json').read_text())
assert len(audit)==11
assert sum(s['hemisphere'] for s in audit.values())==6
assert sum(bool(s['water']) for s in audit.values())==3
for key,scene in audit.items():
 directory=Path('assets/geo')/key
 seen=set()
 for row,part in zip((directory/'parts.txt').read_text().splitlines(),scene['parts']):
  i,j,mode=map(int,row.split())
  assert i==part['texture']
  if mode==0 and any('opaque' in f for f in part['families']):assert part['mode']==0
  suffix='.dome' if mode==2 and i in seen else '.horizon' if mode==9 else '.edge' if part['mode']==7 and i in seen else ''
  geo=directory if key!='Jaguar' else Path('assets/desert')
  assert (geo/(str(i)+suffix)).is_file(),(key,i,suffix)
  seen.add(i)
print('Checked all scene policies and mesh paths')
