"""Adapt translated material shaders to Stage projection and texture formats."""
from pathlib import Path
import concurrent.futures
import io
import re
import struct
import subprocess
import sys
import zipfile

# Stage uses forward Z. Applying max(epsilon*w, z) before clipping makes
# w-z negative behind the eye and cuts visible triangles at the far plane.
# Pass through the original homogeneous position and let Vulkan clip it.
CLIP_DEPTH = re.compile(
    r'(?P<w>%\d+) = OpCompositeExtract %float (?P<pos>%\d+) 3\n'
    r'\s*(?P<eps>%\d+) = OpFMul %float (?P=w) %float_1_1920929en07\n'
    r'\s*(?P<z>%\d+) = OpCompositeExtract %float (?P=pos) 2\n'
    r'\s*(?P<clamp>%\d+) = OpExtInst %float %\d+ NMax (?P=eps) (?P=z)\n'
    r'\s*(?P<out>%\d+) = OpCompositeInsert %v4float (?P=clamp) (?P=pos) 2'
    r'(?=\n\s*%\d+ = OpCompositeInsert %_struct_\d+ (?P=out) %\d+ 0\b)')

# Texture handles are packed by fill_push. The only high word formats
# metal_format can supply are 10, 30, 70, 71, 115 and 186..217. The translated
# Metal XR10 decode (formats 550..554) can never run. Only fold the two
# predicates when the complete descriptor test is recognized.
XR_FORMAT = re.compile(
    r'(?P<word>%\d+) = OpCompositeExtract %uint %\d+ 1\n'
    r'\s*(?P<fmt>%\d+) = OpShiftRightLogical %uint (?P=word) %uint_16\n'
    r'\s*(?P<diff>%\d+) = OpISub %uint (?P=fmt) %uint_550\n'
    r'\s*(?P<test>%\d+) = OpULessThanEqual %bool (?P=diff) %uint_4\n'
    r'\s*%\d+ = OpIEqual %bool (?P=fmt) %uint_550\n'
    r'\s*%\d+ = OpSelect %uint (?P=test) (?P=word) %uint_0\b')


def share_samplers(text):
    """Reuse immutable sampler handles, never texture results or derivatives."""
    types = set(re.findall(r'(%\w+) = OpTypeSampler\b', text))
    pointers = set(re.findall(r'(%\w+) = OpAccessChain %_ptr_UniformConstant_\w+ ', text))
    decorated = set(re.findall(r'OpDecorate (%\w+) ', text))
    loads, aliases = {}, {}
    def rewrite(m):
        result, op, kind, arg, sampler = m.groups()
        if op == 'OpLabel':
            loads.clear()
            aliases.clear()
        elif op == 'OpLoad' and kind in types and arg in pointers and result not in decorated:
            aliases[result] = loads.setdefault((kind, arg), result)
        elif op == 'OpSampledImage' and sampler in aliases:
            return m[0][:m.start(5)-m.start()] + aliases[sampler]
        return m[0]
    return re.sub(r'(%\w+) = (OpLabel|OpLoad|OpSampledImage)(?: (%\w+) (%\w+)(?: (%\w+))?)?$',
                  rewrite, text, flags=re.MULTILINE)


def origin_only(text):
    """HZVK global[0:12] is constant; global[16:20] is the animation clock.

    Accept only the translator's single, direct vec3 origin read. Any other
    use of the address (including another load) requires live frames.
    """
    block = re.search(r'OpTypePointer PushConstant (%_struct_\d+)\b', text)
    if not block or not re.search(rf'OpMemberDecorate {block[1]} 0 Offset 0\b', text):
        return False
    address = re.search(r'(%\d+) = OpAccessChain %_ptr_PushConstant_v2uint %\d+ %uint_0\n'
                        r'\s*(%\d+) = OpLoad %v2uint \1\b', text)
    if not address or len(re.findall(r'OpAccessChain %_ptr_PushConstant_\w+ %\d+ %uint_0\b', text)) != 1:
        return False
    select = re.search(rf'(%\d+) = OpSelect %v2uint %\d+ %\d+ {address[2]}\b', text)
    if not select:
        return False
    pair = re.search(rf'(%\d+) = OpCompositeExtract %uint {select[1]} 0\n'
                     rf'\s*(%\d+) = OpCompositeExtract %uint {select[1]} 1\b', text)
    if not pair:
        return False
    load = re.search(
        rf'(%\d+) = OpIAddCarry %_struct_\d+ {pair[1]} %uint_2147483648\n'
        r'\s*(%\d+) = OpCompositeExtract %uint \1 0\n'
        r'\s*(%\d+) = OpCompositeExtract %uint \1 1\n'
        rf'\s*(%\d+) = OpIAdd %uint {pair[2]} \3\n'
        r'\s*(%\d+) = OpCompositeConstruct %v2uint \2 \4\n'
        r'\s*(%\d+) = OpBitcast %ulong \5\n'
        r'\s*(%\d+) = OpConvertUToPtr %_ptr_PhysicalStorageBuffer_(_struct_\d+) \6\n'
        r'\s*(%\d+) = OpAccessChain %_ptr_PhysicalStorageBuffer_v3float \7 %uint_0\n'
        r'\s*%\d+ = OpLoad %v3float \9 Aligned 4\b', text)
    if not load or not re.search(rf'OpMemberDecorate %{load[8]} 0 Offset 0\b', text):
        return False
    ids = (*address.groups(), *pair.groups(), *load.groups()[1:7], load[9])
    return all(len(re.findall(value + r'\b', text)) == 2 for value in ids) and all(
        len(re.findall(value + r'\b', text)) == 3 for value in (select[1], load[1]))


def static_graph(source):
    # Only the declarations in the graph_compile template may mention time.
    return [line.strip() for line in source.splitlines() if 'camera_time' in line or 'u_time' in line] == [
        'vec4 camera_time;', '#define u_time frame.camera_time.w', '#define u_camera frame.camera_time.xyz']


def material_layouts(apk, static_scenes=None):
    """Intersect fill_push and time-of-day bindings across every use of a program."""
    layouts, daylight = {}, {}
    for path in apk.namelist():
        if not re.fullmatch(r'assets/vk/\w+/draws\.bin', path):
            continue
        data = io.BytesIO(apk.read(path))
        def read(fmt):
            return struct.unpack('<' + fmt, data.read(struct.calcsize('<' + fmt)))
        def string():
            return data.read(read('H')[0]).decode()
        magic, version, variants, draws, textures = read('4sIIII')
        if (magic, version) != (b'HZVK', 7):
            raise ValueError(f'Unknown material layout: {path}')
        for _ in range(textures):
            read('HH')
            string()
        programs, fixed = [], []
        for _ in range(variants):
            name = string()
            programs.append(name)
            _, target, _, attributes = read('BHHB')
            data.seek(struct.calcsize('<BBHH') * attributes, 1)
            _, fields = read('HH')
            # fill_push zeroes the whole 256-byte range, including the
            # translator's trailing "null descriptors" switch.
            words = dict.fromkeys(range(0, 256, 4), 0)
            fragment = {}
            slots = {}
            for _ in range(fields):
                kind, stage, cls, index, offset, size, _ = read('BBBBHHI')
                if kind == 1 and cls == 0:
                    slots[stage, index] = (offset, size)
                if (kind, stage, cls, size) == (1, 16, 0, 8):
                    fragment[index] = offset
                for word in range(offset & ~3, offset + size, 4):
                    words.pop(word, None)
                if kind == 6 and size == 4:
                    if 3 <= index <= 5:
                        words[offset] = index
                    elif not name.startswith('ark_water'):
                        # Water switches samplers between base and detail.
                        words[offset] = 1
            bindings = []
            roles = {}
            for _ in range(read('H')[0]):
                stage, index, role, size, tod, _, _ = read('BBBIHHH')
                roles[stage, index] = role
                if (stage == 16 and role == 0 and index in fragment and
                        tod + 4 <= size and abs(target - tod) >= 4):
                    bindings.append((fragment[index], tod))
            fixed.append(name.startswith('ark_base_') and slots.get((1, 0)) == (0, 8) and
                         slots.keys() == roles.keys() and
                         {k for k, role in roles.items() if role == 2} == {(1, 0)})
            binding = bindings[0] if len(bindings) == 1 else None
            daylight[name] = binding if daylight.get(name, binding) == binding else None
            previous = layouts.get(name, words)
            layouts[name] = {k: v for k, v in words.items() if previous.get(k) == v}
        # The renderer writes the per-draw offsets, not the variant metadata.
        candidates = set()
        for _ in range(draws):
            index = read('H')[0]
            name = programs[index]
            string()
            data.seek(4 * read('H')[0], 1)
            size, tod, anim, frame, _ = read('HHHHH')
            if fixed[index] and anim == frame == 0xffff:
                candidates.add(name)
            else:
                candidates.add(None)
            if daylight[name] and (tod != daylight[name][1] or tod + 4 > size or
                                   abs(anim - tod) < 4 or abs(frame - tod) < 4):
                daylight[name] = None
            data.seek(size, 1)
            if read('B')[0]:
                data.seek(size, 1)
            data.seek(read('H')[0] + 64, 1)
        if static_scenes is None or None in candidates:
            continue
        key = Path(path).parent.name
        graphs, = read('I')
        if draws and not graphs:
            if all(origin_only(subprocess.check_output(['spirv-dis', '-'], input=apk.read(
                    f'assets/vk/spirv/{name}.vert.spv')).decode()) for name in candidates):
                static_scenes.add(key)
        elif graphs and not draws:
            names = set()
            for _ in range(graphs):
                names.add(string())
                string()
                for _ in range(read('H')[0]):
                    string()
                    read('BH')
                read('B')
                for _ in range(read('H')[0]):
                    string()
                    data.seek(16, 1)
                data.seek(64, 1)
            sources = [f'assets/vk/graphs/{key}/{name}/graph.{stage}'
                       for name in names for stage in ('vert', 'frag')]
            if all(n in apk.NameToInfo and static_graph(apk.read(n).decode()) for n in sources):
                static_scenes.add(key)
    return layouts, daylight


def fold_push(text, words):
    block = re.search(r'OpTypePointer PushConstant (%_struct_\d+)\b', text)
    if not block or not words:
        return text
    offsets = dict(re.findall(r'OpMemberDecorate ' + block[1] + r' (\d+) Offset (\d+)', text))
    constants = set(re.findall(r'%uint_(\d+) = OpConstant %uint \1\b', text))
    def fold(m):
        offset = int(offsets.get(m['member'], -1))
        value = str(words.get(offset))
        if value not in constants:
            return m[0]
        return f"{m['access']}{m['result']} = OpCopyObject %uint %uint_{value}"
    return re.sub(r'(?P<access>(?P<ptr>%\d+) = OpAccessChain %_ptr_PushConstant_uint %\d+ %uint_(?P<member>\d+)\n'
                  r'\s*)(?P<result>%\d+) = OpLoad %uint (?P=ptr)$', fold, text, flags=re.MULTILINE)


def daylight_clamp(text, binding):
    """Match guest(address) + 0x80000000 + tod, never the animation clock."""
    if not binding or ' SpecId ' in text:
        return None
    offset, tod = binding
    block = re.search(r'OpTypePointer PushConstant (%_struct_\d+)\b', text)
    if not block:
        return None
    member = re.search(rf'OpMemberDecorate {block[1]} (\d+) Offset {offset}\b', text)
    if not member:
        return None
    load = re.search(rf'(%\d+) = OpAccessChain %_ptr_PushConstant_v2uint %\d+ %uint_{member[1]}\n'
                     r'\s*(%\d+) = OpLoad %v2uint \1\b', text)
    if not load:
        return None
    pair = re.search(rf'(%\d+) = OpCompositeExtract %uint {load[2]} 0\n'
                     rf'\s*(%\d+) = OpCompositeExtract %uint {load[2]} 1\b', text)
    if not pair:
        return None
    match = re.search(
        rf'(%\d+) = OpIAddCarry %_struct_\d+ {pair[1]} %uint_{0x80000000 + tod}\n'
        r'\s*(%\d+) = OpCompositeExtract %uint \1 0\n'
        r'\s*(%\d+) = OpCompositeExtract %uint \1 1\n'
        rf'\s*(%\d+) = OpIAdd %uint {pair[2]} \3\n'
        r'\s*(%\d+) = OpCompositeConstruct %v2uint \2 \4\n'
        r'\s*(%\d+) = OpBitcast %ulong \5\n'
        r'\s*(%\d+) = OpConvertUToPtr %_ptr_PhysicalStorageBuffer_(_struct_\d+) \6\n'
        r'\s*(%\d+) = OpAccessChain %_ptr_PhysicalStorageBuffer_float \7 %uint_0\n'
        r'\s*(%\d+) = OpLoad %float \9 Aligned 4\n'
        r'\s*(?P<tod>%\d+) = (?P<clamp>OpExtInst %float %\d+ NClamp \10 %float_0 %float_1)\b', text)
    if not match or not re.search(rf'OpMemberDecorate %{match[8]} 0 Offset 0\b', text):
        return None
    return match


def specialize_daylight(text, binding):
    match = daylight_clamp(text, binding)
    if not match:
        return text
    # Stage reloads the scene to switch modes. Keep the original night path:
    # folding it changed reflected colors by one code point on Adreno.
    return text[:match.start('clamp')] + 'OpCopyObject %float %float_0' + text[match.end('clamp'):]


def base_blend(text, binding):
    """Identify exactly one night*t + day*(1-t) using the verified Stage t."""
    match = daylight_clamp(text, binding)
    if not match:
        return None
    night = match['tod']
    day = re.search(rf'(%\d+) = OpFSub %float %float_1 {night}\b', text)
    if not day:
        return None
    weights = dict(re.findall(r'(%\d+) = OpFConvert %half (%\d+)\b', text))
    terms = {}
    for m in re.finditer(
            r'(%\d+) = OpCompositeInsert %v4half (%\d+) %\d+ 0\n'
            r'\s*(%\d+) = OpVectorShuffle %v4half \1 %\d+ 0 0 0 0\n'
            r'\s*(%\d+) = OpFMul %v4half %\d+ \3\b', text):
        terms[m[4]] = weights.get(m[2])
    blends = [m for m in re.finditer(r'OpFAdd %v4half (?P<night>%\d+) (?P<day>%\d+)\b', text)
              if terms.get(m['night']) == night and terms.get(m['day']) == day[1]]
    return blends[0] if len(blends) == 1 else None


def remove_identity_decodes(text):
    # After XR folding the shuffle may select only the unmodified sample.
    # Lane 4 starts the second operand only when the first has four lanes.
    vectors = set(re.findall(r'(%\d+) = Op\w+ %v4float\b', text))
    def fold(m):
        if m[1] in vectors and m[2] in vectors:
            return f'OpCopyObject %v4float {m[2]}'
        return m[0]
    return re.sub(r'OpVectorShuffle %v4float (%\d+) (%\d+) 4 5 6 7\b', fold, text)


def specialize(item):
    name, code, output, words, binding = item
    def run(tool, data, *args):
        return subprocess.run([tool, *args], input=data, stdout=subprocess.PIPE, check=True).stdout
    text = run('spirv-dis', code, '-').decode()
    if name.endswith('.vert.spv'):
        fixed, count = CLIP_DEPTH.subn(r'\g<out> = OpCopyObject %v4float \g<pos>', text)
        if count != 1:
            raise ValueError(f'Unexpected Stage clip position in {name}: {count} matches')
        source = run('spirv-as', fixed.encode(), '--target-env', 'spv1.5', '-', '-o', '-')
        run('spirv-val', source, '--target-env', 'vulkan1.2', '-')
        path = output / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(source)
        return count
    def fold(m):
        return m[0].replace(m['fmt']+' %uint_550', '%uint_0 %uint_550')
    folded, count = XR_FORMAT.subn(fold, text)
    # Keep the XR format rewrite limited to texture-heavy programs.
    if count < 4:
        folded, count = text, 0
    reduced = fold_push(folded, words)
    if reduced == text:
        return 0
    source = run('spirv-as', reduced.encode(), '--target-env', 'spv1.5', '-', '-o', '-')
    fast = run('spirv-opt', source, '--target-env=vulkan1.2', '--ccp', '--simplify-instructions',
               '--eliminate-dead-code-aggressive', '--redundancy-elimination', '-', '-o', '-')
    asm = run('spirv-dis', fast, '-').decode()
    shared = share_samplers(asm)
    if shared != asm:
        source = run('spirv-as', shared.encode(), '--target-env', 'spv1.5', '-', '-o', '-')
        fast = run('spirv-opt', source, '--target-env=vulkan1.2',
                   '--eliminate-dead-code-aggressive', '-', '-o', '-')
    run('spirv-val', fast, '--target-env', 'vulkan1.2', '-')
    if len(fast) >= len(code):
        return 0
    final = run('spirv-dis', fast, '-').decode()
    if final.count('OpImageSample') != text.count('OpImageSample'):
        return 0
    path = output / name
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(fast)
    if path.name.startswith('ark_base_') and (blend := base_blend(final, binding)):
        # Stage sets t to exactly 0 or 1 for the lifetime of the pipeline.
        # Keep the active FMul, texture decode and all other uses of t intact.
        programs = {}
        for mode in ('day', 'night'):
            fixed = final[:blend.start()] + 'OpCopyObject %v4half ' + blend[mode] + final[blend.end():]
            source = run('spirv-as', fixed.encode(), '--target-env', 'spv1.5', '-', '-o', '-')
            program = run('spirv-opt', source, '--target-env=vulkan1.2',
                          '--eliminate-dead-code-aggressive', '-', '-o', '-')
            run('spirv-val', program, '--target-env', 'vulkan1.2', '-')
            asm = run('spirv-dis', program, '-').decode()
            if (asm.count('OpImageSample') + 1 != final.count('OpImageSample') or
                    asm.count('OpImageSampleImplicitLod') + 1 != final.count('OpImageSampleImplicitLod')):
                return count
            programs[mode] = program
        for mode, program in programs.items():
            dest = output / 'assets/vk' / mode / path.name
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(program)
    if binding and path.name.startswith(('ark_tree', 'ark_vegetation', 'ark_water')):
        clean = remove_identity_decodes(shared)
        fixed = specialize_daylight(clean, binding)
        if fixed != clean:
            source = run('spirv-as', fixed.encode(), '--target-env', 'spv1.5', '-', '-o', '-')
            # Only unreachable branches may lose samples. Preserve the generic
            # shader above for unknown layouts and the runtime fallback.
            program = run('spirv-opt', source, '--target-env=vulkan1.2', '--ccp',
                          '--eliminate-dead-branches', '--merge-blocks', '--simplify-instructions',
                          '--eliminate-dead-code-aggressive', '-', '-o', '-')
            run('spirv-val', program, '--target-env', 'vulkan1.2', '-')
            dest = output / 'assets/vk/day' / path.name
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(program)
    return count


if __name__ == '__main__':
    with zipfile.ZipFile(sys.argv[1]) as apk:
        static_scenes = set()
        layouts, daylight = material_layouts(apk, static_scenes)
        print('Stage on demand:', sorted(static_scenes))
        for key in static_scenes:
            marker = Path(sys.argv[2]) / 'assets/vk' / key / 'static'
            marker.parent.mkdir(parents=True, exist_ok=True)
            marker.write_bytes(b'1')
        items = []
        for n in apk.namelist():
            if re.fullmatch(r'assets/vk/(?:[A-Za-z0-9_-]+/)+ark_(?:\w+\.frag|base_\w+\.vert)\.spv', n):
                key = Path(n).name.split('.')[0]
                items.append((n, apk.read(n), Path(sys.argv[2]), layouts.get(key), daylight.get(key)))
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        results = list(pool.map(specialize, items))
        for stage in ('vert', 'frag'):
            print('Stage', stage, 'fixes:', sum(c for (n, *_), c in zip(items, results)
                                               if n.endswith(f'.{stage}.spv')))
