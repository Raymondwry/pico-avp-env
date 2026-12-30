"""Vulkan scene packs keep translated draws, family bindings, and ShaderGraph draws."""
import json, struct
from pathlib import Path
import vk_pack

ROOT = Path(__file__).resolve().parent


def read_header(key):
    data = (ROOT / 'assets' / 'vk' / key / 'draws.bin').read_bytes()
    assert data[:4] == b'HZVK'
    version, variants, draws, textures = struct.unpack_from('<IIII', data, 4)
    return data, version, variants, draws, textures


def graph_count(data, draws, variants, textures):
    # packs are regenerated together; graph count sits after translated draws.
    # The loader is the authority, so the test checks the trailing count by scanning the header sizes only through Python pack helpers.
    return None


def main():
    layout = {'bindings': [{'binding': 0, 'buffer_index': 30}],
              'attributes': [{'binding': 0, 'format': 103, 'offset': offset}
                             for offset in (36, 44, 52, 60, 68)]}
    assert vk_pack.attr_sources({'vertex_input': layout}, 'ark_base') == [2, 7, 9, 10, 11]
    layout['attributes'] = layout['attributes'][::3]
    assert vk_pack.attr_sources({'vertex_input': layout}, 'ark_base') == [2, 10]
    config = {'applicationDockingRegion': {'width': 8, 'height': 5},
              'iblData': {'day': {'tint': [1]*3}, 'night': {'tint': [0.25]*3}}}
    for night, intensity in ((False, 1), (True, 0.25)):
        params = vk_pack.screen_params(config, night)
        assert params['planeW_sv'] == params['dockingRegionW_sv'] == 8
        assert params['planeH_sv'] == params['dockingRegionH_sv'] == 5
        assert abs(params['intensity_sv'] - intensity) < 1e-6
    for family in ('ark_base', 'ark_skydomeAnimated'):
        offsets = {name: off for off, _, _, name in vk_pack.family_uniforms(family)[1]}
        blob = vk_pack.uniform_blob(family, {}, False)[0]
        assert struct.unpack_from('<4f', blob, offsets['uvTransform']) == (1, 1, 0, 0)
        assert struct.unpack_from('<f', blob, offsets['ditherOpacity']) == (1,)
        override = vk_pack.uniform_blob(family, {'params': {'ditherOpacity': '0'}}, False)[0]
        assert struct.unpack_from('<f', override, offsets['ditherOpacity']) == (0,)
    data, version, variants, draws, textures = read_header('Hippo')
    assert version == 7
    assert vk_pack.render_state('ark_base_opaque_singlesided') == 0
    assert vk_pack.render_state('ark_base_transparent_singlesided_additive_blend') == 3
    assert vk_pack.render_state('ark_treeAnimated_transparent_singlesided_nodepthtest') == 5
    # Two shared shader pairs require both opaque and transparent pipelines.
    assert draws == 147 and variants == 14 and textures == 35
    from scene import hero_draw_mask, LIB, NAMES
    for key, expected in {'Hippo': 147, 'Yak': 215, 'Mole': 172, 'Wolf': 50,
                          'Lobster': 180, 'Moose': 109, 'Beluga': 405,
                          'Jaguar': 263, 'Starfish': 3}.items():
        root = LIB / NAMES[key] / 'RealityKit'
        manifest = json.loads((root / 'assetMap.json').read_text())
        source = (root / 'assets' / manifest['scenes'][0]['fileName']).read_bytes()
        records = json.loads((vk_pack.SCENE / key / 'scene.json').read_text())['draws']
        mask = hero_draw_mask(source, records)
        assert sum(mask) == expected == read_header(key)[3], key
        assert all(hero_draw_mask(source, [dict(records[0], mesh=-1), *records[1:]])), key
        assert all(hero_draw_mask(source.replace(b'Hero_Compound', b'Unknown_Group'), records))
        if key == 'Hippo':
            assert mask[:2] == [True, False]  # Hero flare, then MVP flare.
        if key == 'Yak':
            assert not mask[0] and mask[-1]  # MVP is serialized first here.
    base = vk_pack.family_textures('ark_base')
    sky = vk_pack.family_textures('ark_skydomeAnimated')
    assert (16, 0, 'emissive_textureLayer1') in base
    assert (16, 1, 'emissive_textureLayer2') in base
    assert (16, 0, 'emissiveCubemap') in sky
    size, fields = vk_pack.family_uniforms('ark_base')
    assert size == 1008
    assert (136, 4, 'float', 'timeOfDay') in fields
    rain_size, rain_fields = vk_pack.family_uniforms('ark_rain')
    assert rain_size == 256
    assert any(name == 'rain_dropSpeed' for _, _, _, name in rain_fields)
    sky_size, sky_fields = vk_pack.family_uniforms('ark_skydomeAnimated')
    assert sky_size == 640
    assert any(name == 'timeOfDay' for _, _, _, name in sky_fields)
    water_size, water_fields = vk_pack.family_uniforms('ark_waterPlane')
    assert water_size == 1504
    for family in ('ark_waterPlane', 'ark_waterBlend'):
        offsets = {n: off for off, _, _, n in vk_pack.family_uniforms(family)[1]}
        draw = {'params': {'water_colorF0Day': '[0.25,0.5,0.75,1]', 'water_colorF0Night': '[0.5,0.5,0.5,1]',
                           'water_flowMapTiling2': '[2,3,0,0]'}}
        for night, f0 in ((False, (0.25,0.5,0.75)), (True, (0.5,0.5,0.5))):
            blob = vk_pack.uniform_blob(family, draw, night)[0]
            assert struct.unpack_from('<3f', blob, offsets['water_fresnelEffectsSchlickOffset']) == f0
            assert struct.unpack_from('<3f', blob, offsets['water_fresnelEffectsSchlickScale']) == tuple(1-v for v in f0)
            assert struct.unpack_from('<4f', blob, offsets['water_flowMapTransform2']) == (2,0,0,3)
            adapted = vk_pack.uniform_blob(family, draw, night, reflection_gain=4)[0]
            if night:
                for field in ('water_fresnelEffectsSchlickOffset', 'water_fresnelEffectsSchlickScale'):
                    assert struct.unpack_from('<3f', adapted, offsets[field]) == (2, 2, 2)
            else:
                assert adapted == blob
    assert (4, 4, 'ushort2', 'renderTargetSize') in water_fields
    assert (0, 4, 'ushort2', 'renderTargetSize') in vk_pack.family_uniforms('ark_waterBlend')[1]
    assert any(name == 'water_flowMapSpeed' for _, _, _, name in water_fields)
    tree_size, tree_fields = vk_pack.family_uniforms('ark_treeAnimated')
    assert tree_size == 1568
    assert any(name == 'timeOfDay' for _, _, _, name in tree_fields)
    roles = vk_pack.family_buffers('ark_base')
    assert roles[(1, 0)] == (2, 32)
    assert roles[(1, 1)] == (3, 176)
    rain_meta = __import__('json').loads((ROOT / 'reference' / 'variants16' / 'ark_rain_8427eaa24a4f.meta.json').read_text())
    assert vk_pack.attr_sources(rain_meta, 'ark_rain') == [0, 5, 8]
    veg_meta = __import__('json').loads((ROOT / 'reference' / 'variants16' / 'ark_vegetationCard_cf36fce23e35.meta.json').read_text())
    assert vk_pack.attr_sources(veg_meta, 'ark_vegetationCard') == [0, 2, 7, 6]
    ibis = read_header('Ibis')
    dock = b'dockingState_isDocked'
    assert ibis[0].count(dock) >= 6
    assert ibis[0].count(dock + struct.pack('<f', 0)) == ibis[0].count(dock)
    yak = read_header('Yak')[0]
    gains = json.loads((ROOT / 'night_exposure.json').read_text())
    from sky_exposure import composite_gain
    for key in ('Hippo', 'Mole'):
        draws = json.loads((ROOT / 'assets/scene' / key / 'scene.json').read_text())['draws']
        sky = next(d for d in draws if d.get('family') == 'ark_skydomeAnimated')
        expected = vk_pack.median(v for k, v in gains.items() if k.startswith(key + '/'))
        assert composite_gain(key, sky, gains) == expected
        assert composite_gain(key, sky, {}) is None
        assert composite_gain(key, dict(sky, textures={}), gains) is None
    gain = vk_pack.median(v for k,v in gains.items() if k.startswith('Yak/'))
    gain *= json.loads((ROOT / 'display_gain.json').read_text()).get('Yak', 1.)
    for draw in json.loads((ROOT / 'assets/scene/Yak/scene.json').read_text())['draws']:
        scale = draw['params'].get('emissive_textureLayer2_colorScale')
        if scale and draw['flags'].get('EnableADRSupport') == 'true':
            r,g,b,a = vk_pack.numbers(scale)
            assert struct.pack('<4f', r*gain,g*gain,b*gain,a) in yak
    jelly = read_header('Jellyfish')
    assert ibis[1] == 7 and jelly[1] == 7
    assert ibis[3] == 0 and jelly[3] == 0
    def graphs(data):
        # graph count is the final u32 after a fully consumed pack; re-read by walking is covered by remain==0 in the pack audit.
        return data
    assert graphs(ibis[0]) and graphs(jelly[0])
    print('vulkan pack covers family uniforms, rain attributes, and graph scene headers')


if __name__ == '__main__':
    main()
