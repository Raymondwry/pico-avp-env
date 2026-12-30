"""Parse RealityKit scene assets into one scene description per environment."""
import json, re, struct, subprocess, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent
LIB = ROOT.parent / 'export' / 'Library'
NAMES = json.loads((ROOT.parent / 'export' / 'names.json').read_text())
MATERIALS = json.loads((ROOT / 'materials.json').read_text()) if (ROOT / 'materials.json').exists() else {}
VARIANTS = json.loads((ROOT / 'reference' / 'variants16' / 'index.json').read_text())['index'] if (ROOT / 'reference' / 'variants16' / 'index.json').exists() else {}
OUT = ROOT / 'assets' / 'scene'


def ktx_bytes(raw):
    i = raw.find(b'\xabKTX')
    if i < 0:
        return None
    data = raw[i:]
    if len(data) < 64:
        return None
    levels = struct.unpack_from('<I', data, 56)[0]
    faces = struct.unpack_from('<I', data, 52)[0]
    meta = struct.unpack_from('<I', data, 60)[0]
    end = 64 + meta
    for _ in range(max(levels, 1)):
        if end + 4 > len(data):
            return None
        size = struct.unpack_from('<I', data, end)[0]
        end += 4 + size * max(faces, 1)
    return data[:end] if end <= len(data) else None


KNOWN_KEYS = (
    b'indexTriangles', b'vertexBitangent', b'vertexColor', b'vertexCount',
    b'vertexNormal', b'vertexPosition', b'vertexTangent', b'vertexUV', b'vertexUV1',
)


def modern_mesh(data):
    i = data.find(b'indexTriangles')
    if i < 0 or data[i + len(b'indexTriangles')] != 0x0A:
        return False
    marker = i + len(b'indexTriangles')
    if marker + 4 > len(data):
        return False
    old_size = struct.unpack_from('<I', data, marker)[0]
    return old_size > len(data) - marker - 4


def key_end(data, start, key):
    pos = start
    longer = [item for item in KNOWN_KEYS if item != key and item.startswith(key)]
    while True:
        found = data.find(key, pos)
        if found < 0:
            raise ValueError(key)
        if any(data.startswith(item, found) for item in longer):
            pos = found + 1
            continue
        return found + len(key)


def stream(data, start, prefix, modern):
    return block(data, start, prefix, modern)


def block(data, start, key, modern):
    j = key_end(data, start, key)
    if modern:
        if data[j] != 0x0A:
            raise ValueError(key)
        tag = data[j + 1]
        if tag >= 0x91:
            width = 4 if tag == 0x93 else tag - 0x90
            if not 1 <= width <= 4 or j + 2 + width > len(data):
                raise ValueError(key)
            size = int.from_bytes(data[j + 2:j + 2 + width], 'little')
            j += 2 + width
        elif tag >= 0x70:
            size = tag - 0x70
            j += 2
        else:
            raise ValueError(key)
    else:
        size = struct.unpack_from('<I', data, j)[0]
        j += 4
    out = data[j:j + size]
    if size <= 0 or len(out) != size:
        raise ValueError(key)
    return out


def mesh_parts(path):
    data = path.read_bytes()
    modern = modern_mesh(data)
    parts = []
    for match in re.finditer(b'indexTriangles', data):
        start = match.start()
        try:
            indices = block(data, start, b'indexTriangles', modern)
            positions = stream(data, start, b'vertexPosition', modern)
        except (ValueError, struct.error):
            continue
        if len(positions) % 12 or len(indices) < 6:
            continue
        count = len(positions) // 12
        if len(indices) % 2 == 0 and max(memoryview(indices).cast('H')) < count:
            width = 2
        elif len(indices) % 4 == 0 and max(memoryview(indices).cast('I')) < count:
            width = 4
            indices = b''.join(struct.pack('<H', i) for i in memoryview(indices).cast('I'))
        else:
            continue
        if len(indices) % 6:
            continue
        try:
            normals = stream(data, start, b'vertexNormal', modern)
        except (ValueError, struct.error):
            normals = b''
        try:
            uv = block(data, start, b'vertexUV', modern)
        except (ValueError, struct.error):
            uv = b'\0' * (count * 8)
        extras = {}
        end = data.find(b'indexTriangles', start + 1)
        part_data = data[start:end if end >= 0 else len(data)]
        for key, width in ((b'vertexUV1', 8), (b'primvars:uv2', 8), (b'primvars:uv3', 8), (b'vertexTangent', 12), (b'vertexColor', 16)):
            try:
                raw = block(part_data, 0, key, modern)
            except (ValueError, struct.error):
                raw = b''
            if raw and len(raw) == count * width:
                name = {b'primvars:uv2':'vertexUV1', b'primvars:uv3':'vertexUV2'}.get(key,key.decode())
                extras.setdefault(name, raw)
        # Legacy assets store a length-prefixed UV stream under an alias.
        # The primvars entry itself can be a short string naming that stream.
        for channel in range(1, 5):
            name = f'vertexUV{channel}'
            if name in extras:
                continue
            semantic = f'primvars:uv{channel+1}'.encode()
            aliases = [name.encode(), semantic]
            try:
                alias = block(part_data, 0, semantic, modern)
                if re.fullmatch(rb'[a-zA-Z_][a-zA-Z_0-9]{0,63}', alias):
                    aliases.append(alias)
            except (ValueError, IndexError, struct.error):
                pass
            for alias in aliases:
                try:
                    start_at = 0 if modern else part_data.find(struct.pack('<I',len(alias))+alias)+4
                    if not modern and start_at == 3:
                        continue
                    raw = block(part_data, start_at, alias, modern)
                except (ValueError, IndexError, struct.error):
                    continue
                if len(raw) == count * 8:
                    extras[name] = raw
                    break
        if normals and len(normals) != count * 12:
            normals = b''
        if len(uv) != count * 8:
            uv = b'\0' * (count * 8)
        if not normals:
            normals = bytearray(count * 12)
            pos = memoryview(positions).cast('f')
            idx = memoryview(indices).cast('H')
            acc = [0.0] * (count * 3)
            for t in range(0, len(idx), 3):
                a, b, c = idx[t] * 3, idx[t + 1] * 3, idx[t + 2] * 3
                e1 = (pos[b] - pos[a], pos[b + 1] - pos[a + 1], pos[b + 2] - pos[a + 2])
                e2 = (pos[c] - pos[a], pos[c + 1] - pos[a + 1], pos[c + 2] - pos[a + 2])
                fx = e1[1] * e2[2] - e1[2] * e2[1]
                fy = e1[2] * e2[0] - e1[0] * e2[2]
                fz = e1[0] * e2[1] - e1[1] * e2[0]
                for v in (a, b, c):
                    acc[v] += fx
                    acc[v + 1] += fy
                    acc[v + 2] += fz
            for v in range(count):
                x, y, z = acc[v * 3:v * 3 + 3]
                n = (x * x + y * y + z * z) ** 0.5 or 1.0
                struct.pack_into('<fff', normals, v * 12, x / n, y / n, z / n)
            normals = bytes(normals)
        name = b''
        window = data[max(0, start - 220):start]
        found = re.findall(rb'[A-Za-z][A-Za-z0-9_./]{4,}', window)
        if found:
            name = found[-1]
        parts.append(dict(name=name.decode(errors='ignore'), positions=positions, normals=normals, uv=uv, indices=indices, width=width, extras=extras))
    return parts


def hero_draw_mask(data, draws):
    """Select the full-quality branch without collapsing instances within it."""
    keep = [True] * len(draws)
    if not all(name in data for name in (b'Hero_Compound', b'MVP_Day', b'MVP_Night')):
        return keep
    # Combined scenes serialize entities in preorder. The count immediately
    # before each first child belongs to its parent, not to the child itself.
    nodes = list(re.finditer(
        rb'(.{8})(.{4})([ -~]{0,160})[\x00\x01].{4}IL\x8b0\xb6\x17D\x00\x00', data, re.S))
    stack, branches, paths = [], [], set()
    for i, node in enumerate(nodes):
        if struct.unpack('<QI', node[1] + node[2]) != (i + 2, len(node[3])):
            return keep
        while stack and not stack[-1][1]:
            stack.pop()
        if stack:
            stack[-1][1] -= 1
        elif i:
            return keep
        end = nodes[i + 1].start() if i + 1 < len(nodes) else len(data)
        children = struct.unpack_from('<I', data, end - 4)[0] if end < len(data) else 0
        stack.append([node[3], children])
        path = tuple(item[0] for item in stack)
        paths.add(path)
        for mesh in re.finditer(rb'Mesh_(\d+)\.compiledmesh', data[node.end():end]):
            if path[:2] != (b'', b'Root') or len(path) < 3:
                return keep
            branches.append((int(mesh[1]), path[2]))
    required = {(b'', b'Root', *p) for p in (
        (b'Hero', b'Hero_Compound'), (b'MVP', b'MVP_Day'), (b'MVP', b'MVP_Night'), (b'Common',))}
    if any(left for _, left in stack) or not required <= paths:
        return keep
    if not any(group == b'Hero' for _, group in branches):
        return keep
    # One mesh occurrence expands to consecutive parts. Never guess an
    # occurrence from mesh ID alone: Hero and MVP can share the same mesh.
    result = []
    run = -1
    for draw in draws:
        if draw.get('part') == 0:
            run += 1
        if not 0 <= run < len(branches) or draw.get('mesh') != branches[run][0]:
            return keep
        result.append(branches[run][1] != b'MVP')
    return result if run + 1 == len(branches) else keep


def scene_runs(scene_bytes, assets):
    runs = []
    pending = []
    for match in re.finditer(rb'(Material|Mesh)_(\d+)\.compiled', scene_bytes):
        kind, index = match[1], int(match[2])
        if kind == b'Material':
            pending.append(index)
        else:
            runs.append((index, pending))
            pending = []
    if runs:
        return runs
    pending_mesh = None
    pending_materials = []
    for dep in assets[0]['internalDependencies']:
        names = assets[dep]['fileNames']
        if not names:
            continue
        name = names[0]
        if name.startswith('Mesh_'):
            mesh = int(name.split('_')[1].split('.')[0])
            if pending_mesh is not None:
                runs.append((pending_mesh, pending_materials))
                pending_materials = []
            elif pending_materials:
                runs.append((mesh, pending_materials))
                pending_materials = []
                pending_mesh = None
                continue
            pending_mesh = mesh
        elif name.startswith('Material_'):
            pending_materials.append(int(name.split('_')[1].split('.')[0]))
    if pending_mesh is not None:
        runs.append((pending_mesh, pending_materials))
    return runs


def material_info(key, material):
    scene = MATERIALS.get(key, {})
    item = scene.get('materials', {}).get(material, {})
    graph = item.get('graph')
    family = scene.get('graphs', {}).get(graph, {}).get('name') if graph else None
    variant = VARIANTS.get(f'{key}/{material}', {})
    label = variant.get('label') or ''
    return dict(
        textures=item.get('textures', {}),
        params=item.get('params', {}),
        flags=item.get('flags', {}),
        graph=graph,
        family=family or (label.rsplit('_', 1)[0] if label else None),
        variant=label or None,
        adapt=variant.get('adapt', False),
    )


def card_transforms(data):
    # Inline RealityKit TRS immediately followed by a single material and mesh.
    # A shared mesh cannot safely be baked with one instance's transform.
    records = re.finditer(
        rb'IL\x8b0\xb6\x17D\x00\x00(.{40})I\r\x8a\$\x00{5}\x01\x00\x00\x00'
        rb'.{4}Material_\d+\.compiledmaterial.{4}Mesh_(\d+)\.compiledmesh', data, re.S)
    result = {}
    for record in records:
        mesh = int(record[2])
        if data.count(b'Mesh_' + record[2] + b'.compiledmesh') == 1:
            result[mesh] = struct.unpack('<10f', record[1])
    return result


def place_card(part, trs):
    if not trs or len(part['positions']) != 48 or len(part['indices']) != 12:
        return part
    sx, sy, sz, x, y, z, w, tx, ty, tz = trs
    if trs == (1, 1, 1, 0, 0, 0, 1, 0, 0, 0):
        return part
    if abs(x*x+y*y+z*z+w*w-1) > 1e-4 or min(sx, sy, sz) <= 0:
        return part

    def rotate(a, b, c):
        u, v, r = 2*(y*c-z*b), 2*(z*a-x*c), 2*(x*b-y*a)
        return a+w*u+y*r-z*v, b+w*v+z*u-x*r, c+w*r+x*v-y*u

    positions, normals = bytearray(), bytearray()
    for a, b, c in struct.iter_unpack('<3f', part['positions']):
        i, j, k = rotate(a*sx, b*sy, c*sz)
        positions.extend(struct.pack('<3f', i+tx, j+ty, k+tz))
    for a, b, c in struct.iter_unpack('<3f', part['normals']):
        i, j, k = rotate(a/sx, b/sy, c/sz)
        length = (i*i+j*j+k*k)**0.5 or 1
        normals.extend(struct.pack('<3f', i/length, j/length, k/length))
    return dict(part, positions=bytes(positions), normals=bytes(normals))


def write_mesh(path, part):
    count = len(part['positions']) // 12
    extras = part.get('extras') or {}
    tail = b''
    if extras:
        tail = b'HZMX' + struct.pack('<I', len(extras))
        for name, raw in extras.items():
            encoded = name.encode()
            tail += struct.pack('<H', len(encoded)) + encoded + struct.pack('<I', len(raw)) + raw
    path.write_bytes(struct.pack('<II', count, len(part['indices']) // 2) + part['positions'] + part['normals'] + part['uv'] + part['indices'] + tail)


def reality_dump(bundle):
    binary = ROOT / 'scene_rk'
    source = ROOT / 'scene.swift'
    if not binary.exists() or binary.stat().st_mtime < source.stat().st_mtime:
        built = subprocess.run(['swiftc', '-parse-as-library', str(source), '-o', str(binary)], capture_output=True, text=True)
        if built.returncode:
            return None
    ran = subprocess.run([str(binary), str(bundle)], capture_output=True)
    if ran.returncode:
        return None
    return json.loads(ran.stdout)


def export_scene(key, folder):
    assets = folder / 'RealityKit' / 'assets'
    maps = json.loads((folder / 'RealityKit' / 'assetMap.json').read_text())
    scene_name = maps['scenes'][0]['fileName']
    scene_bytes = (assets / scene_name).read_bytes()
    dest = OUT / key
    (dest / 'mesh').mkdir(parents=True, exist_ok=True)
    (dest / 'tex').mkdir(parents=True, exist_ok=True)
    textures = {}
    for item in maps['assets']:
        if not item['fileNames']:
            continue
        name = item['fileNames'][0]
        if name.endswith('.compiledtexture'):
            packed = ktx_bytes((assets / name).read_bytes())
            if packed:
                index = int(name.split('_')[1].split('.')[0])
                (dest / 'tex' / f'{index}.ktx').write_bytes(packed)
                fmt, width, height, faces, levels = struct.unpack_from('<I4xII8xII', packed, 28)
                textures[index] = dict(file=f'tex/{index}.ktx', format=fmt, width=width, height=height, faces=faces, levels=levels, source=item['metadata'].get('RTT_SourceFilename') or item['metadata'].get('Engine/RE-debugName'))
    meshes = {}
    draws = []
    runs = scene_runs(scene_bytes, maps['assets'])
    transforms = card_transforms(scene_bytes)
    mesh_ids = sorted({mesh for mesh, _ in runs} | {int(p.stem.split('_')[1]) for p in assets.glob('Mesh_*.compiledmesh')})
    for mid in mesh_ids:
        path = assets / f'Mesh_{mid}.compiledmesh'
        if not path.exists():
            continue
        parts = mesh_parts(path)
        meshes[mid] = []
        for part_index, part in enumerate(parts):
            rel = f'mesh/{mid}_{part_index}.bin'
            write_mesh(dest / rel, place_card(part, transforms.get(mid)) if len(parts) == 1 else part)
            meshes[mid].append(dict(file=rel, name=part['name'], vertices=len(part['positions']) // 12, indices=len(part['indices']) // 2))
    bound = set()
    names = {}
    for item in maps['assets']:
        if item['fileNames'] and item['fileNames'][0].startswith('Material_'):
            names[item['metadata'].get('Engine/RE-debugName') or item['fileNames'][0]] = item['fileNames'][0]
    for mesh, materials in runs:
        parts = meshes.get(mesh, [])
        if not parts:
            continue
        chosen = materials or [None]
        if len(chosen) == len(parts):
            paired = list(zip(range(len(parts)), chosen))
        elif len(chosen) == 1:
            paired = [(part_index, chosen[0]) for part_index in range(len(parts))]
        else:
            paired = [(part_index, chosen[min(part_index, len(chosen) - 1)]) for part_index in range(len(parts))]
            for material in chosen:
                if material not in [item[1] for item in paired]:
                    paired.append((0, material))
        for part_index, material in paired:
            part = parts[part_index]
            if material is None:
                draws.append(dict(mesh=mesh, part=part_index, file=part['file'], material=None, textures={}, params={}, flags={}, graph=None, family=None, variant=None, adapt=False))
            else:
                material_name = f'Material_{material}.compiledmaterial'
                draws.append(dict(mesh=mesh, part=part_index, file=part['file'], material=material_name, **material_info(key, material_name)))
            bound.add(mesh)
    for mid, parts in meshes.items():
        if mid in bound:
            continue
        for part_index, part in enumerate(parts):
            draws.append(dict(mesh=mid, part=part_index, file=part['file'], material=None, textures={}, params={}, flags={}, graph=None, family=None, variant=None, adapt=False))
    bundle = folder / 'Original' / f'{key}.reality'
    if not bundle.exists():
        bundle = folder / 'Original' / 'Atmosphere.reality'
    rk = reality_dump(bundle) if bundle.exists() else None
    audio = sorted(p.name for p in (folder / 'Original').glob('*') if p.suffix.lower() in {'.m4a', '.flac', '.wav'})
    description = dict(
        key=key,
        title=NAMES[key],
        scene=scene_name,
        source='realitykit' if rk else 'compiled',
        entities=rk['entities'] if rk else [],
        meshes=sum(len(v) for v in meshes.values()),
        materials=len(list(assets.glob('Material_*.compiledmaterial'))),
        graphs=len(list(assets.glob('ShaderGraph_*.compiledshadergraph'))),
        textures=textures,
        draws=draws,
        audio=audio,
        realitykit_surfaces=len(rk['surfaces']) if rk else 0,
    )
    if rk:
        rk_draws = []
        for i, surface in enumerate(rk['surfaces']):
            rel = f'mesh/rk_{i}.bin'
            finite = lambda values: [v if isinstance(v, (int, float)) and v == v and abs(v) != float('inf') else 0.0 for v in values]
            positions = struct.pack('<%sf' % len(surface['positions']), *finite(surface['positions']))
            normals = struct.pack('<%sf' % len(surface['normals']), *finite(surface['normals'])) if surface['normals'] else b'\0' * (len(surface['positions']) // 3 * 12)
            uv = struct.pack('<%sf' % len(surface['uv']), *finite(surface['uv'])) if surface['uv'] else b'\0' * (len(surface['positions']) // 3 * 8)
            if len(normals) != len(surface['positions']) // 3 * 12:
                normals = b'\0' * (len(surface['positions']) // 3 * 12)
            if len(uv) != len(surface['positions']) // 3 * 8:
                uv = b'\0' * (len(surface['positions']) // 3 * 8)
            indices = b''.join(struct.pack('<H', i) for i in surface['indices']) if surface['indices'] and max(surface['indices']) < 65536 else b''
            if not indices:
                continue
            extras = surface.get('extras') or {}
            tail = b''
            packed_extras = []
            widths = {'uv1': 4, 'uv2': 4, 'uv3': 4, 'uv4': 4, 'uv5': 4, 'uv6': 4, 'displayColor': 3, 'emitterUV': 2, 'attenuationUV': 2, 'st': 2}
            verts = len(surface['positions']) // 3
            for name, width in widths.items():
                values = extras.get(name)
                if not values or len(values) != verts * width:
                    continue
                packed_extras.append((name, struct.pack('<%sf' % len(values), *finite(values))))
            if packed_extras:
                tail = b'HZMX' + struct.pack('<I', len(packed_extras))
                for name, raw in packed_extras:
                    encoded = name.encode()
                    tail += struct.pack('<H', len(encoded)) + encoded + struct.pack('<I', len(raw)) + raw
            (dest / rel).write_bytes(struct.pack('<II', len(surface['positions']) // 3, len(surface['indices'])) + positions + normals + uv + indices + tail)
            material_name = names.get(surface['material'])
            info = material_info(key, material_name) if material_name else dict(textures={}, params={}, flags={}, graph=None, family=surface['material'] or None, variant=None, adapt=False)
            rk_draws.append(dict(entity=surface['entity'], material=material_name, name=surface['material'], file=rel, transform=surface['transform'], vertices=len(surface['positions']) // 3, indices=len(surface['indices']), **info))
        description['realitykit'] = rk_draws
        if rk_draws:
            description['draws'] = rk_draws
    (dest / 'scene.json').write_text(json.dumps(description, indent=2, ensure_ascii=False))
    return description


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    summary = []
    for key, title in NAMES.items():
        folder = LIB / title
        if not (folder / 'RealityKit' / 'assetMap.json').exists():
            print('missing', key, title)
            continue
        info = export_scene(key, folder)
        summary.append(dict(key=key, source=info['source'], meshes=info['meshes'], draws=len(info['draws']), textures=len(info['textures']), graphs=info['graphs'], realitykit=info['realitykit_surfaces'], audio=len(info['audio'])))
        print(key, info['source'], 'meshes', info['meshes'], 'draws', len(info['draws']), 'tex', len(info['textures']), 'rk', info['realitykit_surfaces'])
    (OUT / 'index.json').write_text(json.dumps(summary, indent=2))


if __name__ == '__main__':
    main()
