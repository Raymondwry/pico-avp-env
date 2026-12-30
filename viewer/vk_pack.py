"""Pack exported scenes into the binary the Vulkan OpenXR renderer loads."""
import json, math, plistlib, re, shutil, struct
from statistics import median
from pathlib import Path

ROOT = Path(__file__).resolve().parent
SCENE = ROOT / 'assets' / 'scene'
VARIANTS = ROOT / 'reference' / 'variants16'
SPIRV = ROOT / 'assets' / 'vk' / 'spirv'
OUT = ROOT / 'assets' / 'vk'
IR = (ROOT / 'reference' / 'ark.ll').read_text()

KIND = {
    'SlotGuestBase': 1,
    'ZeroAddress': 4,
    'SlotBounds': 5,
    'ConstexprSampler': 6,
}
SOURCE = {'pos': 0, 'nrm': 1, 'uv': 2, 'pos4': 3, 'zero': 4, 'particle': 5, 'tangent': 6, 'uv1': 7, 'color': 8, 'uv2': 9, 'uv3': 10, 'uv4': 11}
ROLE = {'uniforms': 0, 'constants': 1, 'global': 2, 'view': 3, 'instance': 4}
FORMAT_WIDTH = {103: 2, 106: 3, 109: 4}
INPUT_SOURCE = {
    'position': SOURCE['pos'],
    'normal': SOURCE['nrm'],
    'tangent': SOURCE['tangent'],
    'texcoord': SOURCE['uv'],
    'texcoord2': SOURCE['uv2'],
    'texcoord1': SOURCE['uv1'],
    'cloudFlowTexcoord': SOURCE['uv3'],
    'texcoord4': SOURCE['uv4'],
    'color': SOURCE['color'],
    'particleID': SOURCE['particle'],
}
TEXTURE_ALIAS = {'textureBlueNoise': ('textureRainNoise',)}


def family_slice(family, stage):
    marker = f'source_filename = "{family}_{stage}"'
    start = IR.find(marker)
    if start < 0:
        return ''
    end = IR.find('source_filename = ', start + len(marker))
    return IR[start:end if end > 0 else None]


def family_textures(family):
    found = []
    seen = set()
    for stage in ('Vertex', 'Fragment'):
        marker = f'source_filename = "{family}_{stage}"'
        start = IR.find(marker)
        if start < 0:
            continue
        end = IR.find('source_filename = ', start + len(marker))
        block = IR[start:end if end > 0 else None]
        for index, name in re.findall(
            r'!"air\.texture", !"air\.location_index", i32 (\d+), i32 \d+.*?!"air\.arg_name", !"([^"]+)"',
            block,
        ):
            key = (stage, int(index))
            if key in seen:
                continue
            seen.add(key)
            found.append((1 if stage == 'Vertex' else 16, int(index), name))
    return found


def family_uniforms(family):
    for stage in ('Fragment', 'Vertex'):
        block = family_slice(family, stage)
        named = re.search(
            rf'!"air\.struct_type_info", (!\d+).*?!"air\.arg_type_size", i32 (\d+).*?!"air\.arg_type_name", !"{re.escape(family)}_Uniforms"',
            block,
        )
        if not named:
            continue
        node = re.search(r'^' + re.escape(named.group(1)) + r' = !\{(.*)\}$', block, re.M)
        if not node:
            return int(named.group(2)), []
        fields = re.findall(r'i32 (\d+), i32 (\d+), i32 \d+, !"([^"]+)", !"([^"]+)"', node.group(1))
        return int(named.group(2)), [(int(off), int(width), kind, name) for off, width, kind, name in fields]
    return 0, []


def family_buffers(family):
    found = {}
    for stage, stage_id in (('Vertex', 1), ('Fragment', 16)):
        block = family_slice(family, stage)
        for size, index, name in re.findall(
            r'!"air\.buffer_size", i32 (\d+), !"air\.location_index", i32 (\d+).*?!"air\.arg_type_name", !"([^"]+)"',
            block,
        ):
            role = ROLE['uniforms']
            if name == 'RuntimeFunctionConstants':
                role = ROLE['constants']
            elif name == 'ark_re_global_constants':
                role = ROLE['global']
            elif name == 'ark_re_view_constants':
                role = ROLE['view']
            elif name == 'ark_re_instance_constants':
                role = ROLE['instance']
            elif not name.endswith('_Uniforms'):
                continue
            found[(stage_id, int(index))] = (role, int(size))
    return found


def family_inputs(family):
    block = family_slice(family, 'Vertex')
    return [
        (int(location), int(FORMAT_WIDTH.get({'float2': 103, 'float3': 106, 'float4': 109}.get(typ, 0), 0) or {'float2': 2, 'float3': 3, 'float4': 4}[typ]), name)
        for location, typ, name in re.findall(
            r'!"air\.vertex_input".*?"air\.location_index", i32 (\d+).*?"air\.arg_type_name", !"([^"]+)".*?"air\.arg_name", !"([^"]+)"',
            block,
        )
    ]


def numbers(value):
    if isinstance(value, (int, float)):
        return [float(value)]
    text = str(value).strip()
    if text.startswith('['):
        return [float(part) for part in text.strip('[]').split(',') if part.strip()]
    try:
        return [float(text)]
    except ValueError:
        return []


def write_value(blob, offset, kind, values):
    if not values:
        return
    if kind in ('float', 'half'):
        struct.pack_into('<e' if kind == 'half' else '<f', blob, offset, values[0])
    elif kind == 'uint':
        struct.pack_into('<I', blob, offset, int(values[0]))
    elif kind.startswith('float'):
        count = {'float2': 2, 'float3': 3, 'float4': 4, 'float4x4': 16}.get(kind, 0)
        packed = (values + [0.0] * count)[:count]
        if count:
            struct.pack_into('<' + 'f' * count, blob, offset, *packed)


def water_params(params, night):
    result = dict(params)
    for base, suffix in [('water_flowMap', ''), ('water_flowMap', '2')] + [
            ('water_normal' + mode + layer, '') for mode in ('Day', 'Night') for layer in ('1', '2')]:
        x, y = numbers(params.get(base + 'Tiling' + suffix, '[1,1]'))[:2]
        angle = float(params.get(base + 'Rotation' + suffix, 0))
        c, s = math.cos(angle), math.sin(angle)
        result.setdefault(base + 'Transform' + suffix, [x*c, x*s, -y*s, y*c])
    mode = 'Night' if night else 'Day'
    f0 = numbers(params.get('water_colorF0' + mode, '[0,0,0]'))[:3]
    f90 = numbers(params.get('water_colorF90' + mode, '[1,1,1]'))[:3]
    result.setdefault('water_fresnelEffectsSchlickOffset', f0)
    result.setdefault('water_fresnelEffectsSchlickScale', [b-a for a,b in zip(f0,f90)])
    return result


def uniform_blob(family, draw, night, exposure=1.0, reflection_gain=1.0):
    size, fields = family_uniforms(family)
    size = max(size, 16)
    blob = bytearray(size)
    params = draw.get('params') or {}
    if family in ('ark_waterPlane', 'ark_waterBlend'):
        params = water_params(params, night)
    for offset, width, kind, name in fields:
        if kind == 'float4x4':
            ident = [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]
            write_value(blob, offset, kind, ident)
        elif name == 'uvTransform' or name.endswith('_uvTransform'):
            write_value(blob, offset, kind, [1, 1, 0, 0])
        elif name == 'timeScale_transform':
            write_value(blob, offset, kind, [1, 0])
        elif name.endswith('Scale') and kind == 'float4':
            write_value(blob, offset, kind, [1, 1, 1, 1])
        elif name in ('intensity_sv', 'contentBrightnessScale', 'contentBrightnessIntensity', 'ditherOpacity', 'shaderGamma'):
            write_value(blob, offset, kind, [2.2 if name == 'shaderGamma' else 1])
        elif name == 'invShaderGamma':
            write_value(blob, offset, kind, [1 / 2.2])
        if name in params:
            values = numbers(params[name])
            # The shader multiplies linear IBL by (offset + scale * Fresnel).
            # Adapt that product independently of the shore's emissive layer.
            if night and name in ('water_fresnelEffectsSchlickOffset', 'water_fresnelEffectsSchlickScale'):
                values = [v * reflection_gain for v in values]
            # Adapt only night RGB before the shader mixes layers into UNORM.
            if name in ('emissive_textureLayer2_colorScale', 'emissive_textureLayer2_colorBias',
                        'skydome_textureLayer2_static_colorScale', 'skydome_textureLayer2_static_colorBias'):
                values = [v * exposure for v in values[:3]] + values[3:]
            write_value(blob, offset, kind, values)
        if name == 'timeOfDay':
            write_value(blob, offset, kind, [1.0 if night else 0.0])
    time_offset = next((offset for offset, _, _, name in fields if name == 'timeOfDay'), 0xFFFF)
    anim_offset = next((offset for offset, _, kind, name in fields if name in ('time', 'frameTime') and kind == 'float'), 0xFFFF)
    frame = next(((offset, 2 if kind.startswith('ushort') else 4) for offset, _, kind, name in fields if name == 'frameCount'), (0xFFFF, 0))
    return bytes(blob), time_offset, anim_offset, frame[0], frame[1]


def family_constants(family, draw):
    blob = bytearray(1224)
    flags = draw.get('flags') or {}
    for stage in ('Fragment', 'Vertex'):
        block = family_slice(family, stage)
        named = re.search(r'!"air\.struct_type_info", (!\d+).*?!"air\.arg_type_name", !"RuntimeFunctionConstants"', block)
        if not named:
            continue
        node = re.search(r'^' + re.escape(named.group(1)) + r' = !\{(.*)\}$', block, re.M)
        if not node:
            continue
        for offset, name in re.findall(r'i32 (\d+), i32 8, i32 \d+, !"ulong", !"([^"]+)"', node.group(1)):
            value = flags.get(name)
            number = 0
            if name == 'timeOfDay_ternary':
                number = 0
            elif value in ('true', 'True', True, '1', 1):
                number = 1
            elif value not in (None, 'false', 'False', False, '0', 0):
                try:
                    number = int(float(value))
                except (TypeError, ValueError):
                    number = 0
            struct.pack_into('<Q', blob, int(offset), number)
        break
    return bytes(blob)


def attr_sources(meta, family):
    inputs = family_inputs(family)
    # Specialization compacts Vulkan locations, but preserves Metal byte offsets.
    descriptor = ROOT / 'reference' / 'native15' / f'{family}.json'
    by_offset = {}
    if descriptor.exists():
        attributes = json.loads(descriptor.read_text())['attributes']
        for index, width, name in inputs:
            attr = attributes.get(str(index))
            if attr and name in INPUT_SOURCE:
                by_offset[attr['buffer_index'], attr['offset'], width] = INPUT_SOURCE[name]
    buffers = {b['binding']: b['buffer_index'] for b in meta['vertex_input'].get('bindings', [])}
    sources = []
    cursor = 0
    for attr in meta['vertex_input']['attributes']:
        width = FORMAT_WIDTH.get(attr['format'])
        source = SOURCE['zero']
        if width:
            while cursor < len(inputs) and inputs[cursor][1] != width:
                cursor += 1
            if cursor < len(inputs):
                source = INPUT_SOURCE.get(inputs[cursor][2], SOURCE['zero'])
                cursor += 1
        elif attr['format'] == 109 and attr['offset'] == 0:
            source = SOURCE['pos4']
        key = (buffers.get(attr.get('binding')), attr['offset'], width)
        sources.append(by_offset.get(key, source))
    return sources


def push_fields(meta):
    fields = []
    buffers = {}
    push_bytes = 0
    for stage in meta['interface']['push']:
        stage_id = 1 if stage['stage'] == 'Vertex' else 16
        span = stage.get('push_range')
        if span:
            push_bytes = max(push_bytes, span[0] + span[1])
        for field in stage['fields']:
            loc = field['loc'].get('Push')
            if not loc:
                continue
            spec = field['field']
            if spec == 'ZeroAddress':
                fields.append((4, stage_id, 0, 0, loc['offset'], field['size'], 0))
            elif isinstance(spec, dict) and 'SlotGuestBase' in spec:
                slot = spec['SlotGuestBase']
                cls = {'Buffer': 0, 'Texture': 1, 'Sampler': 2}.get(slot['class'], 0)
                fields.append((1, stage_id, cls, slot['index'], loc['offset'], field['size'], 0))
            elif isinstance(spec, dict) and 'SlotBounds' in spec:
                slot = spec['SlotBounds']
                fields.append((5, stage_id, 0, slot['index'], loc['offset'], field['size'], 0))
            elif isinstance(spec, dict) and 'ConstexprSampler' in spec:
                words = spec['ConstexprSampler']['sampler']['Constexpr']
                # Metal constexpr U/V/W address codes occupy three bits each.
                slot = {0x49: 3, 0: 4, 0xdb: 5}.get(words[0] & 511, 0)
                fields.append((6, stage_id, 2, slot, loc['offset'], field['size'], 0))
            else:
                fields.append((0, stage_id, 0, 0, loc['offset'], field['size'], 0))
    for slot in meta['interface']['slots']:
        key, info = slot
        if key['class'] != 'Buffer':
            continue
        window = info['Buffer']['window']['Bounded']
        stage_id = 1 if key['stage'] == 'Vertex' else 16
        need = window['start'] + window['len']
        prev = buffers.get((stage_id, key['index']), 0)
        buffers[(stage_id, key['index'])] = max(prev, need, 16)
    return push_bytes, fields, buffers


def put_str(out, text):
    data = text.encode()
    out += struct.pack('<H', len(data))
    out += data


def render_state(definition):
    tokens = definition.split('_')
    return (int('transparent' in tokens) | (int('additive' in tokens) << 1)
            | (int('nodepthtest' in tokens) << 2))


def screen_params(config, night):
    region = config['applicationDockingRegion']
    # The standalone viewer has no video feed. Its white fallback sampler
    # supplies neutral illumination at the environment's ambient luminance.
    tint = config['iblData']['night' if night else 'day']['tint']
    # The fallback feed is normalized white. Preserve the authored night/day
    # ratio without attenuating the baked surface a second time by day tint.
    def luminance(rgb):
        return sum(c*w for c,w in zip(rgb, (0.2126, 0.7152, 0.0722)))
    reference = luminance(config['iblData']['day']['tint']) or 1.
    return dict(planeW_sv=region['width'], planeH_sv=region['height'],
                dockingRegionW_sv=region['width'], dockingRegionH_sv=region['height'],
                lightspillAmplitudeScale=1, lightspillExtentScale=1,
                lightspillVideoAverageMix=config.get('lightspillTuning', {}).get('videoAverageMix', 0),
                videoAverageColor=tint,
                intensity_sv=luminance(tint) / reference)


def pack_scene(key, exposures=None):
    from sky_exposure import composite_gain
    material_index = json.loads((VARIANTS / 'index.json').read_text())['index']
    folder = SCENE / key
    scene = json.loads((folder / 'scene.json').read_text())
    draws = [draw for draw in scene.get('draws') or [] if draw.get('variant')]
    if draws:
        from scene import hero_draw_mask, LIB, NAMES
        source = LIB / NAMES[key] / 'RealityKit'
        manifest = json.loads((source / 'assetMap.json').read_text())
        data = (source / 'assets' / manifest['scenes'][0]['fileName']).read_bytes()
        draws = [draw for draw, keep in zip(draws, hero_draw_mask(data, draws)) if keep]
    # An unscaled environment cubemap shares a horizon with the terrain.
    # Applying display exposure only to ADR layers creates a visible seam.
    if any(draw.get('family') == 'ark_waterPlane' for draw in draws) and any(
        draw.get('family', '').startswith('ark_skydome')
        and 'emissiveCubemap' in (draw.get('textures') or {})
        and 'skydome_textureLayer2_static' not in draw['textures']
        for draw in draws
    ):
        exposures = None
    # The exposure survey samples only a subset of the meshes. Unsampled ADR
    # layers must share their scene's adaptation, not default to unit exposure.
    display = json.loads((ROOT / 'display_gain.json').read_text()).get(key, 1.)
    if exposures and display != 1.:
        exposures = {name: value * display for name, value in exposures.items()
                     if name.startswith(key + '/')}
    sky_pattern = 'skydome_textureLayer{}_static'
    gains = [v for name, v in (exposures or {}).items() if name.startswith(key + '/')]
    scene_gain = median(gains) if gains else 1.0
    def layer_gain(textures, pattern, fallback):
        pair = [textures.get(pattern.format(i), '') for i in (1, 2)]
        ids = [re.fullmatch(r'Texture_(\d+)\.compiledtexture', name) for name in pair]
        return (exposures or {}).get(f'{key}/{ids[0][1]}/{ids[1][1]}', fallback) if all(ids) else 1.0

    sky_gain = next((composite_gain(key, d, exposures or {}) or layer_gain(d['textures'], sky_pattern, 1.0) for d in draws
                     if d.get('family', '').startswith('ark_skydome')
                     and sky_pattern.format(2) in (d.get('textures') or {})), 1.0)
    textures = scene.get('textures') or {}
    variants = []
    variant_index = {}
    packed_draws = []
    library = ROOT.parent / 'export'
    original = library / 'Library' / json.loads((library / 'names.json').read_text())[key] / 'Original'
    config = plistlib.loads((original / 'Config.plist').read_bytes())
    for draw in draws:
        name = draw['variant']
        meta_path = VARIANTS / f'{name}.meta.json'
        vert = VARIANTS / f'{name}.vert.spv'
        frag = VARIANTS / f'{name}.frag.spv'
        if not meta_path.exists() or not vert.exists() or not frag.exists():
            continue
        state = render_state(material_index[key + '/' + draw['material']]['definition'])
        pipeline = (name, state)
        if pipeline not in variant_index:
            meta = json.loads(meta_path.read_text())
            variant_index[pipeline] = len(variants)
            variants.append((name, meta, draw.get('family') or name.rsplit('_', 1)[0], state))
        family = draw.get('family') or name.rsplit('_', 1)[0]
        textures_by_name = draw.get('textures') or {}
        pattern = sky_pattern if family.startswith('ark_skydome') else 'emissive_textureLayer{}'
        fallback = scene_gain if draw.get('flags', {}).get('EnableADRSupport') == 'true' else 1.0
        exposure = layer_gain(textures_by_name, pattern, fallback)
        # The night shader scales the complete sky, including the static layer.
        if composite_gain(key, draw, exposures or {}) is not None:
            exposure = 1.0
        screen_only = (draw.get('flags', {}).get('isEnabled_sv') == 'true'
                       and all(draw['flags'].get(f'emissive_layer{i}IsEnabled') == 'false' for i in (1, 2))
                       and 'illumination_sv' not in textures_by_name)
        if screen_only:
            params = draw.get('params') or {}
            draw = dict(draw, params={**screen_params(config, False), **params})
        blob, time_offset, anim_offset, frame_offset, frame_width = uniform_blob(family, draw, False, exposure)
        constants = family_constants(family, draw)
        slots = family_textures(family)
        bound = []
        material_textures = draw.get('textures') or {}
        for stage, index, tex_name in slots:
            source = material_textures.get(tex_name)
            tex_id = 0xFFFF
            if not source:
                for alias in TEXTURE_ALIAS.get(tex_name, ()):
                    source = material_textures.get(alias)
                    if source:
                        break
            if source:
                parsed = int(source.split('_')[1].split('.')[0])
                if str(parsed) in textures:
                    tex_id = parsed
            bound.append((stage, index, tex_id))
        transform = draw.get('transform') or [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]
        if len(transform) == 16:
            matrix = transform
        else:
            matrix = [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]
        night_blob = b''
        if family in ('ark_waterPlane', 'ark_waterBlend'):
            reflection_gain = sky_gain if textures_by_name.get('ibl_textureLayer2') else 1.0
            night_blob = uniform_blob(family, draw, True, exposure, reflection_gain)[0]
        if screen_only:
            night_draw = dict(draw, params={**screen_params(config, True), **params})
            night_blob = uniform_blob(family, night_draw, True, exposure)[0]
        packed_draws.append((variant_index[pipeline], draw['file'], bound, blob, time_offset, anim_offset, frame_offset, frame_width, constants, matrix, night_blob))
    graph_draws = [draw for draw in scene.get('draws') or [] if draw.get('graph')]
    if graph_draws:
        if config.get('orbital'):
            from orbit import place_draws
            place_draws(original, ROOT / 'assets' / 'geo' / key, config, graph_draws,
                        mesh_root=ROOT / 'assets' / 'scene' / key, destination=OUT / key)
    out = bytearray(b'HZVK')
    out += struct.pack('<IIII', 7, len(variants), len(packed_draws), len(textures))
    for tex_id, info in textures.items():
        out += struct.pack('<HH', int(tex_id), int(info['faces']))
        put_str(out, f"scene/{key}/{info['file']}")
    for name, meta, family, state in variants:
        put_str(out, name)
        uniform_size, layout = family_uniforms(family)
        target = next((off for off, _, kind, field in layout
                       if kind == 'ushort2' and field == 'renderTargetSize'), 0xFFFF)
        out += struct.pack('<BH', state, target)
        stride = meta['vertex_input']['bindings'][0]['stride']['Static']
        sources = attr_sources(meta, family)
        out += struct.pack('<HB', stride, len(sources))
        for attr, source in zip(meta['vertex_input']['attributes'], sources):
            out += struct.pack('<BBHH', attr['location'], source, attr['format'], attr['offset'])
        push_bytes, fields, buffers = push_fields(meta)
        roles = family_buffers(family)
        _, time_offset, anim_offset, frame_offset, frame_width = uniform_blob(family, {'params': {}}, False)
        out += struct.pack('<HH', push_bytes, len(fields))
        for field in fields:
            out += struct.pack('<BBBBHHI', *field)
        out += struct.pack('<H', len(buffers))
        for (stage, index), size in sorted(buffers.items()):
            role, full = roles.get((stage, index), (ROLE['uniforms'], max(size, uniform_size, 16)))
            out += struct.pack('<BBBIHHH', stage, index, role, full, time_offset if role == ROLE['uniforms'] else 0xFFFF, anim_offset if role == ROLE['uniforms'] else 0xFFFF, frame_offset if role == ROLE['uniforms'] else 0xFFFF)
    for variant, mesh, bound, blob, time_offset, anim_offset, frame_offset, frame_width, constants, matrix, night_blob in packed_draws:
        out += struct.pack('<H', variant)
        put_str(out, f'scene/{key}/{mesh}')
        out += struct.pack('<H', len(bound))
        for stage, index, tex_id in bound:
            out += struct.pack('<BBH', stage, index, tex_id)
        out += struct.pack('<HHHHH', len(blob), time_offset, anim_offset, frame_offset, frame_width)
        out += blob
        out += struct.pack('<B', bool(night_blob)) + night_blob
        out += struct.pack('<H', len(constants))
        out += constants
        out += struct.pack('<16f', *matrix)
    out += struct.pack('<I', len(graph_draws))
    for draw in graph_draws:
        stem = draw['graph'].split('.')[0]
        meta_path = OUT / 'graphs' / key / stem / 'graph.json'
        meta = json.loads(meta_path.read_text()) if meta_path.exists() else {'textures': [], 'cubes': [], 'kinds': {}, 'opaque': False, 'uniforms': []}
        put_str(out, stem)
        prefix = 'vk' if draw.get('local_mesh') else 'scene'
        put_str(out, f"{prefix}/{key}/{draw['file']}")
        textures_bound = dict(draw.get('textures') or {})
        resource_alias = {
            'resource_35377645617983': 'texture0',
            'resource_35270271435583': 'texture1',
            'resource_34673270981439': 'texture0',
            'resource_22892175688015': 'texture0',
            'resource_21865678504271': 'texture1',
        }
        kinds = meta.get('kinds') or {}
        out += struct.pack('<H', len(meta['textures']))
        for name in meta['textures']:
            original_name = name.split('__wrap_', 1)[0]
            source = textures_bound.get(original_name) or textures_bound.get(resource_alias.get(original_name, ''))
            tex_id = 0xFFFF
            if source:
                parsed = int(source.split('_')[1].split('.')[0])
                if str(parsed) in textures:
                    tex_id = parsed
            kind = {'2d': 0, 'cube': 1, '3d': 2, 'array': 3}.get(kinds.get(name, 'cube' if name in (meta.get('cubes') or []) else '2d'), 0)
            # Lower two bits remain texture kind. Zero upper bits retain repeat.
            modes = ('repeat','clamp_to_edge','mirrored_repeat','clamp_to_zero')
            u,v = meta.get('address', {}).get(name, ('repeat','repeat'))
            kind |= (modes.index(u) << 2) | (modes.index(v) << 4)
            put_str(out, name)
            out += struct.pack('<BH', kind, tex_id)
        out += struct.pack('<B', 1 if meta.get('opaque') else 0)
        params = draw.get('params') or {}
        out += struct.pack('<H', len(meta['uniforms']))
        for uniform in meta['uniforms']:
            # The archived docking state refers to a lit screen in the source
            # compositor. Horizon does not supply a screen light-spill layer.
            values = [0.0] if uniform['name'] in ('dockingState_isDocked', 'dockingState_isTransitioning') else numbers(params.get(uniform['name'], 0))
            while len(values) < 4:
                values.append(0.0)
            put_str(out, uniform['name'])
            out += struct.pack('<4f', *values[:4])
        out += struct.pack('<16f', *draw.get('placement', (1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1)))
    dest = OUT / key
    dest.mkdir(parents=True, exist_ok=True)
    (dest / 'draws.bin').write_bytes(out)
    return len(packed_draws), len(variants), len(out)


def main():
    SPIRV.mkdir(parents=True, exist_ok=True)
    for label in json.loads((VARIANTS / 'index.json').read_text())['results']:
        for stage in ('vert', 'frag'):
            src = VARIANTS / f'{label}.{stage}.spv'
            shutil.copy2(src, SPIRV / src.name)
    exposures = json.loads((ROOT / 'night_exposure.json').read_text())
    total = 0
    for folder in sorted(p for p in SCENE.iterdir() if p.is_dir()):
        draws, variants, size = pack_scene(folder.name, exposures)
        packed = json.loads((folder / 'scene.json').read_text())
        graphs = sum(1 for draw in packed.get('draws') or [] if draw.get('graph'))
        total += draws + graphs
        print(f'{folder.name} draws {draws} graphs {graphs} variants {variants} pack {size}')
    import sky_exposure
    sky_exposure.build()
    print('packed draws', total)


if __name__ == '__main__':
    main()
