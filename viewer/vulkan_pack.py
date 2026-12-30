"""Pack one exported draw into the buffers the Vulkan offscreen probe reads."""
import json, math, struct
from pathlib import Path

ROOT = Path(__file__).resolve().parent
SCENE = ROOT / 'assets' / 'scene' / 'Hippo'
OUT = ROOT / 'assets' / 'draw' / 'Hippo'


def mesh_vertices(path):
    data = path.read_bytes()
    vertices, indices = struct.unpack_from('<II', data)
    positions = data[8:8 + vertices * 12]
    normals = data[8 + vertices * 12:8 + vertices * 24]
    uv = data[8 + vertices * 24:8 + vertices * 32]
    index = data[8 + vertices * 32:]
    packed = bytearray(vertices * 76)
    xs, ys, zs = [], [], []
    for i in range(vertices):
        px, py, pz = struct.unpack_from('<3f', positions, i * 12)
        nx, ny, nz = struct.unpack_from('<3f', normals, i * 12)
        u, v = struct.unpack_from('<2f', uv, i * 8)
        struct.pack_into('<3f', packed, i * 76, px, py, pz)
        struct.pack_into('<3f', packed, i * 76 + 12, nx, ny, nz)
        struct.pack_into('<2f', packed, i * 76 + 36, u, v)
        xs.append(px); ys.append(py); zs.append(pz)
    return packed, index, vertices, indices, (min(xs), min(ys), min(zs), max(xs), max(ys), max(zs))


def main():
    scene = json.loads((SCENE / 'scene.json').read_text())
    draw = next(item for item in scene['draws'] if item['material'] == 'Material_4.compiledmaterial')
    packed, index, vertices, indices, bounds = mesh_vertices(SCENE / draw['file'])
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / 'vertices.bin').write_bytes(packed)
    (OUT / 'indices.bin').write_bytes(index)
    textures = []
    for slot, key in enumerate(('emissive_textureLayer1', 'emissive_textureLayer2')):
        name = draw['textures'][key]
        index_tex = int(name.split('_')[1].split('.')[0])
        info = scene['textures'][str(index_tex)]
        (OUT / f'tex{slot}.ktx').write_bytes((SCENE / info['file']).read_bytes())
        textures.append(info)
    cx = (bounds[0] + bounds[3]) * 0.5
    cy = (bounds[1] + bounds[4]) * 0.5
    cz = (bounds[2] + bounds[5]) * 0.5
    radius = max(bounds[3] - bounds[0], bounds[5] - bounds[2], 0.5)
    eye = (cx + radius * 0.15, cy + radius * 0.85, cz + radius * 0.95)
    meta = {
        'draw': draw,
        'vertices': vertices,
        'indices': indices,
        'bounds': bounds,
        'eye': eye,
        'target': (cx, cy, cz),
        'textures': textures,
        'variant': draw['variant'],
    }
    (OUT / 'draw.json').write_text(json.dumps(meta, indent=2))
    print(draw['file'], vertices, indices, draw['variant'], bounds, math.dist(eye, (cx, cy, cz)))


if __name__ == '__main__':
    main()
