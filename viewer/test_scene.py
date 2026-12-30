import json, struct
from pathlib import Path

ROOT = Path(__file__).resolve().parent
OUT = ROOT / 'assets' / 'scene'
NAMES = json.loads((ROOT.parent / 'export' / 'names.json').read_text())
LIGHTS = {'Bat', 'Finch', 'Sparrow', 'Swan', 'Wren'}


def check_card_transform():
    from scene import card_transforms, mesh_parts, place_card
    assets = ROOT.parent / 'export' / 'Library' / NAMES['Yak'] / 'RealityKit'
    manifest = json.loads((assets / 'assetMap.json').read_text())
    data = (assets / 'assets' / manifest['scenes'][0]['fileName']).read_bytes()
    part, = mesh_parts(assets / 'assets' / 'Mesh_74.compiledmesh')
    placed = place_card(part, card_transforms(data)[74])
    # RealityKit's world matrix applied to the first local corner (-5, 0, -5).
    corner = struct.unpack_from('<3f', placed['positions'])
    assert all(abs(a-b) < .01 for a,b in zip(corner, (-14619.99, 8023.64, 2979.47)))
    assert placed['uv'] == part['uv'] and placed['indices'] == part['indices']
    assert 74 not in card_transforms(data + b'Mesh_74.compiledmesh')


check_card_transform()


def mesh_ok(path):
    data = path.read_bytes()
    vertices, indices = struct.unpack_from('<II', data)
    expect = 8 + vertices * 32 + indices * 2
    assert vertices > 0 and indices >= 3 and indices % 3 == 0, path
    if len(data) > expect:
        assert data[expect:expect+4] == b'HZMX', path
        count, = struct.unpack_from('<I', data, expect + 4)
        expect += 8
        seen = set()
        for _ in range(count):
            n, = struct.unpack_from('<H', data, expect)
            expect += 2
            name = data[expect:expect+n].decode()
            assert name and name not in seen, path
            seen.add(name)
            expect += n
            size, = struct.unpack_from('<I', data, expect)
            assert size in (vertices*8, vertices*12, vertices*16), path
            if name in ('vertexUV1', 'vertexUV2', 'vertexUV3', 'vertexUV4'):
                assert size == vertices*8, path
            expect += 4 + size
    assert len(data) == expect, path
    return vertices, indices


index = json.loads((OUT / 'index.json').read_text())
assert [item['key'] for item in index] == list(NAMES)
for key in NAMES:
    scene = json.loads((OUT / key / 'scene.json').read_text())
    assert scene['key'] == key and scene['title'] == NAMES[key]
    assert (OUT / key / 'scene.json').is_file()
    for texture in scene['textures'].values():
        packed = (OUT / key / texture['file']).read_bytes()
        assert packed.startswith(b'\xabKTX') and texture['levels'] >= 1
    if key in LIGHTS:
        assert scene['meshes'] == 0 and scene['draws'] == [] and scene['audio']
        continue
    assert scene['draws'] and scene['meshes'] > 0
    for draw in scene['draws']:
        mesh_ok(OUT / key / draw['file'])
        if draw.get('entity') == 'SceneUnderstanding':
            continue
        assert draw.get('material') and draw.get('family'), (key, draw.get('file'), draw.get('material'))

hippo = json.loads((OUT / 'Hippo' / 'scene.json').read_text())
terrain = [draw for draw in hippo['draws'] if draw['material'] == 'Material_4.compiledmaterial']
assert len(terrain) == 1 and terrain[0]['variant'] == 'ark_base_6dc01abba594'
dome = [draw for draw in hippo['draws'] if draw['material'] == 'Material_20.compiledmaterial']
assert len(dome) == 1 and dome[0]['mesh'] == 49 and dome[0]['variant'] == 'ark_skydomeAnimated_58c46f063592'
assert hippo['textures']['30']['faces'] == 6 and hippo['textures']['30']['levels'] == 12

ibis = json.loads((OUT / 'Ibis' / 'scene.json').read_text())
aurora = [draw for draw in ibis['draws'] if str(draw.get('family', '')).startswith('ark_aurora_ribbon_')]
assert {draw['family'] for draw in aurora} == {'ark_aurora_ribbon_01', 'ark_aurora_ribbon_02', 'ark_aurora_ribbon_03'}
assert all(draw['graph'] and draw['material'] for draw in aurora)
assert ibis['graphs'] == 24 and ibis['realitykit_surfaces'] == 47

jelly = json.loads((OUT / 'Jellyfish' / 'scene.json').read_text())
assert jelly['meshes'] == 138 and jelly['realitykit_surfaces'] == 273 and jelly['graphs'] == 24
assert any(draw.get('family') == 'jupiter_rings' for draw in jelly['draws'])
assert any((draw.get('family') or '').startswith('terrain_atlas_') for draw in jelly['draws'])

starfish = json.loads((OUT / 'Starfish' / 'scene.json').read_text())
assert starfish['meshes'] == 3 and len(starfish['draws']) == 3
print('scene export covers compiled meshes, aurora graphs, jupiter surfaces and light atmospheres')
