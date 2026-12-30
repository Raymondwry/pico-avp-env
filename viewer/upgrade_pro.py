import sys, json, zipfile, struct, re, math, shutil
from pathlib import Path
sys.path.insert(0, '/Users/wangruiyang/Desktop/pico/export')
from unpack import read

VIEWER = Path('/Users/wangruiyang/Desktop/pico/viewer')
ASSETS = VIEWER / 'assets'
QA_ASSETS = VIEWER / 'gles/qa/assets'

def block(d, i, key, modern=False):
    j = d.index(key, i) + len(key)
    if modern:
        n = d[j+1] - 144
        if n <= 0: return d[j+2:j+2+n+32]
        if n == 3: n = 4
        size = int.from_bytes(d[j+2:j+2+n], 'little'); j += 2 + n
    else:
        size = struct.unpack_from('<I', d, j)[0]; j += 4
    return d[j:j+size]

def compute_smooth_normals(pos_bytes, idx_bytes):
    nv = len(pos_bytes) // 12
    ni = len(idx_bytes) // 2
    pos = struct.unpack(f'<{nv*3}f', pos_bytes)
    idx = struct.unpack(f'<{ni}H', idx_bytes)
    nx = [0.0] * nv
    ny = [0.0] * nv
    nz = [0.0] * nv
    for t in range(0, ni, 3):
        a, b, c = idx[t], idx[t+1], idx[t+2]
        ax, ay, az = pos[a*3], pos[a*3+1], pos[a*3+2]
        bx, by, bz = pos[b*3], pos[b*3+1], pos[b*3+2]
        cx, cy, cz = pos[c*3], pos[c*3+1], pos[c*3+2]
        e1x, e1y, e1z = bx-ax, by-ay, bz-az
        e2x, e2y, e2z = cx-ax, cy-ay, cz-az
        fx = e1y*e2z - e1z*e2y
        fy = e1z*e2x - e1x*e2z
        fz = e1x*e2y - e1y*e2x
        nx[a] += fx; ny[a] += fy; nz[a] += fz
        nx[b] += fx; ny[b] += fy; nz[b] += fz
        nx[c] += fx; ny[c] += fy; nz[c] += fz
    out = []
    for i in range(nv):
        x, y, z = nx[i], ny[i], nz[i]
        l = math.sqrt(x*x + y*y + z*z)
        if l > 1e-8:
            inv = 1.0 / l
            out.extend([x*inv, y*inv, z*inv])
        else:
            out.extend([0.0, 1.0, 0.0])
    return struct.pack(f'<{nv*3}f', *out)

def extract_ktx_2d(z, tid, dst):
    if dst.exists():
        return
    d = read(z, z.getinfo(f'assets/Texture_{tid}.compiledtexture'))
    i = d.find(b'\xabKTX'); assert i >= 0
    b = d[i:]
    fmt,_,w,h,_,arr,faces,levels,meta = struct.unpack_from('<9I', b, 28)
    assert faces == 1 and arr == 0
    j = 64 + meta
    for _ in range(levels):
        j += 4 + struct.unpack_from('<I', b, j)[0]
    dst.write_bytes(b[:j])
    print(f"  +tex {dst.relative_to(ASSETS)}: {w}x{h} fmt={hex(fmt)} ({j/1048576:.1f}MB)")

def detect_geo_version(raw):
    if not raw: return 0
    for ver, stride in ((2, 32), (1, 20)):
        off = 0; ok = True
        while off < len(raw):
            if off + 8 > len(raw): ok = False; break
            nv, ni = struct.unpack_from('<II', raw, off); off += 8
            step = nv * stride + ni * 2
            if nv == 0 or ni == 0 or off + step > len(raw): ok = False; break
            off += step
        if ok and off == len(raw): return ver
    return 0

def extract_meshes_v1(z, mids, dst, modern=False, append=False):
    if append and dst.exists() and detect_geo_version(dst.read_bytes()) == 2:
        print(f"  =mesh {dst.relative_to(ASSETS)} already V2, skip append")
        return True
    chunks = []
    for mid in mids:
        fn = f'assets/Mesh_{mid}.compiledmesh'
        if fn not in z.namelist(): continue
        d = read(z, z.getinfo(fn))
        for m in re.finditer(b'indexTriangles', d):
            i = m.start()
            try:
                idx = block(d, i, b'indexTriangles', modern)
                pos = block(d, i, b'vertexPosition', modern)
                uv = block(d, i, b'vertexUV', modern)
                if len(idx)%6 != 0 or len(pos)%12 != 0 or len(pos)//12 != len(uv)//8:
                    continue
                if max(memoryview(idx).cast('H')) >= len(pos)//12:
                    continue
                chunks.append(struct.pack('<II', len(pos)//12, len(idx)//2) + pos + uv + idx)
            except Exception:
                continue
    if not chunks:
        print(f"  !no chunks for {dst.relative_to(ASSETS)} from {mids[:5]}")
        return False
    mode = 'ab' if append else 'wb'
    with open(dst, mode) as out:
        for c in chunks: out.write(c)
    print(f"  +mesh {dst.relative_to(ASSETS)} ({'append' if append else 'write'}): {len(chunks)} subs from {len(mids)} meshes")
    return True

def ensure_part(parts_file, k, nk, mode):
    lines = [l.strip() for l in parts_file.read_text().splitlines() if l.strip()]
    lines = [l for l in lines if l.split()[0] != str(k)]
    lines.append(f"{k} {nk} {mode}")
    order = {'2': 0, '0': 1, '1': 2, '3': 3, '4': 4, '5': 5}
    lines.sort(key=lambda l: order.get(l.split()[-1], 9))
    parts_file.write_text('\n'.join(lines) + '\n')

def open_reality(name, folder='environments'):
    return zipfile.ZipFile(next(Path(f'/Users/wangruiyang/Desktop/pico/export/{folder}').glob(f'*/AssetData/{name}.reality')))

def meshes_matching(z, pred):
    am = json.loads(z.read('assetMap.json'))['assets']
    out = []
    for a in am:
        if not a['fileNames']: continue
        fn = a['fileNames'][0]
        if not fn.startswith('Mesh_'): continue
        src = a.get('metadata', {}).get('RTT_SourceFilename', '').lower()
        if pred(src):
            out.append(int(fn[5:-13]))
    return sorted(out)

# First: check if geo files are already V2 (magic marker file) so script is idempotent
v2_marker = ASSETS / '.geo_v2'
if not v2_marker.exists():
    # --- 1. Export missing hero meshes (V1 format first, then upgrade all to V2 uniformly) ---
    print("=== 1. Hippo hero meshes (sun flare, moon, rocksprites, plants) ===")
    zh = open_reality('Hippo')
    extract_ktx_2d(zh, 0, ASSETS/'geo/Hippo/0.ktx')
    if extract_meshes_v1(zh, [0], ASSETS/'geo/Hippo/0'):
        ensure_part(ASSETS/'geo/Hippo/parts.txt', 0, 0, 3) # Daytime additive sun flare
    extract_ktx_2d(zh, 29, ASSETS/'geo/Hippo/29.ktx')
    if extract_meshes_v1(zh, [48], ASSETS/'geo/Hippo/29'):
        ensure_part(ASSETS/'geo/Hippo/parts.txt', 29, 29, 4) # Nighttime moon card
    extract_ktx_2d(zh, 26, ASSETS/'geo/Hippo/26.ktx')
    plants_h = meshes_matching(zh, lambda s: 'plants.' in s)
    if extract_meshes_v1(zh, plants_h, ASSETS/'geo/Hippo/26'):
        ensure_part(ASSETS/'geo/Hippo/parts.txt', 26, 26, 1)
    rock_extra = meshes_matching(zh, lambda s: 'rocksprite' in s or 'rockribbon' in s)
    extract_meshes_v1(zh, rock_extra, ASSETS/'geo/Hippo/1', append=True)

    print("=== 2. Mole hero meshes (lake rocks + 27 treeline alpha_sort bands) ===")
    zm = open_reality('Mole')
    extract_meshes_v1(zm, [30], ASSETS/'geo/Mole/8', append=True) # geometry_lake_rocks
    treelines = meshes_matching(zm, lambda s: 'treeline_alpha_sort' in s)
    extract_meshes_v1(zm, treelines, ASSETS/'geo/Mole/0', append=True)

    print("=== 3. Yak hero meshes (heroTrees + prop_geo + moon_card + 55 foreground ribbons) ===")
    zy = open_reality('Yak')
    hero_trees_y = meshes_matching(zy, lambda s: 'herotrees' in s)
    extract_meshes_v1(zy, hero_trees_y, ASSETS/'geo/Yak/7', append=True)
    props_y = meshes_matching(zy, lambda s: 'prop_geo' in s)
    extract_ktx_2d(zy, 5, ASSETS/'geo/Yak/5.ktx')
    if extract_meshes_v1(zy, props_y, ASSETS/'geo/Yak/5'):
        ensure_part(ASSETS/'geo/Yak/parts.txt', 5, 5, 0)
    extract_ktx_2d(zy, 44, ASSETS/'geo/Yak/44.ktx')
    if extract_meshes_v1(zy, [74], ASSETS/'geo/Yak/44'):
        ensure_part(ASSETS/'geo/Yak/parts.txt', 44, 44, 4)
    ribbons_y = meshes_matching(zy, lambda s: 'ribbon' in s)
    extract_ktx_2d(zy, 3, ASSETS/'geo/Yak/3.ktx')
    if extract_meshes_v1(zy, ribbons_y, ASSETS/'geo/Yak/3'):
        ensure_part(ASSETS/'geo/Yak/parts.txt', 3, 3, 1)

    print("=== 4. Moose hero meshes (night Earth card + daytime Sun card) ===")
    zmo = open_reality('Moose')
    extract_ktx_2d(zmo, 21, ASSETS/'geo/Moose/21.ktx')
    if extract_meshes_v1(zmo, [1], ASSETS/'geo/Moose/21'):
        ensure_part(ASSETS/'geo/Moose/parts.txt', 21, 21, 4) # Nighttime Earth in lunar sky!
    extract_ktx_2d(zmo, 24, ASSETS/'geo/Moose/24.ktx')
    if extract_meshes_v1(zmo, [3], ASSETS/'geo/Moose/24'):
        ensure_part(ASSETS/'geo/Moose/parts.txt', 24, 24, 3) # Daytime Sun flare

    print("=== 5. Beluga hero meshes (shoreline sand, hole patch, bg island) ===")
    zb = open_reality('Beluga')
    extract_meshes_v1(zb, [0, 13, 14], ASSETS/'geo/Beluga/0', append=True)

    print("=== 6. Lobster hero meshes (PlaneRegion/L1/L2 grass + trees_ribbon) ===")
    zl = open_reality('Lobster')
    for label, pred, tid in [
        ('plane_grass', lambda s: 'planeregion_grass' in s, 21),
        ('l1_grass', lambda s: 'l1_grass' in s, 14),
        ('l2_grass', lambda s: 'l2_grass' in s, 16),
    ]:
        mids = meshes_matching(zl, pred)
        if mids:
            extract_ktx_2d(zl, tid, ASSETS/f'geo/Lobster/{tid}.ktx')
            if extract_meshes_v1(zl, mids, ASSETS/f'geo/Lobster/{tid}'):
                ensure_part(ASSETS/'geo/Lobster/parts.txt', tid, tid, 1)
    tree_rib = meshes_matching(zl, lambda s: 'trees_ribbon' in s)
    if tree_rib:
        extract_meshes_v1(zl, tree_rib, ASSETS/'geo/Lobster/10', append=True)

    print("=== 7. Jellyfish terrain materials ===")
    zj = open_reality('Jellyfish')
    for tid in (15, 19, 22, 24):
        extract_ktx_2d(zj, tid, ASSETS/f'geo/Jellyfish/{tid}.ktx')
    # Mesh_0 has no terrain material; Texture_0 is the sun mask.

    # --- 2. Upgrade ALL geometry files (geo/*/* and desert/*) from V1 to V2 (Pos + Smooth Normal + UV) ---
    print("=== 8. Upgrading ALL geometry files to V2 (Pos + Smooth Normal + UV) ===")
    geo_files = []
    for d in sorted((ASSETS/'geo').iterdir()):
        if not d.is_dir(): continue
        for f in sorted(d.iterdir()):
            if f.is_file() and f.name.isdigit():
                geo_files.append(f)
    for f in sorted((ASSETS/'desert').iterdir()):
        if f.is_file() and f.name.isdigit():
            geo_files.append(f)

    total_verts = 0
    upgraded = 0
    for gf in geo_files:
        raw = gf.read_bytes()
        ver = detect_geo_version(raw)
        if ver == 2:
            continue
        assert ver == 1, f"unknown geo format in {gf}"
        off = 0
        out = bytearray()
        chunks = 0
        while off < len(raw):
            nv, ni = struct.unpack_from('<II', raw, off); off += 8
            pos = raw[off : off + nv*12]; off += nv*12
            uv = raw[off : off + nv*8]; off += nv*8
            idx = raw[off : off + ni*2]; off += ni*2
            norm = compute_smooth_normals(pos, idx)
            out.extend(struct.pack('<II', nv, ni))
            out.extend(pos)
            out.extend(norm)
            out.extend(uv)
            out.extend(idx)
            total_verts += nv
            chunks += 1
        assert off == len(raw), f"size mismatch in {gf}"
        gf.write_bytes(out)
        upgraded += 1
        print(f"  V2 {str(gf.relative_to(ASSETS)):22s}: {chunks:3d} chunks, {len(out)/1048576:5.2f}MB")

    v2_marker.write_text('v2\n')
    print(f"Upgraded {upgraded}/{len(geo_files)} geometry files to V2! New vertices: {total_verts:,}")
else:
    print("Already V2, skipping.")
