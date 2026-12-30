import json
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
print('material totals and graph counts passed')
