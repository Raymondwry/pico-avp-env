"""Compile RealityKit ShaderGraph assets to GLSL and SPIR-V."""
import json, plistlib, re, struct, subprocess
from statistics import median
from pathlib import Path

ROOT = Path(__file__).resolve().parent
EXPORT = ROOT.parent / 'export' / 'Library'
OUT = ROOT / 'assets' / 'vk' / 'graphs'
SCENES = {'Ibis': 'Thórsmörk', 'Jellyfish': 'Jupiter'}

WIDTH = {
    'bool': 1, 'int': 1, 'integer': 1, 'half': 1, 'float': 1,
    'half2': 2, 'float2': 2, 'vector2': 2,
    'half3': 3, 'float3': 3, 'vector3': 3, 'color3': 3, 'color3h': 3,
    'half4': 4, 'float4': 4, 'vector4': 4, 'color4': 4, 'color4h': 4, 'color4f': 4,
}


def glsl_type(width):
    return {1: 'float', 2: 'vec2', 3: 'vec3', 4: 'vec4'}[width]


def literal(value, typ):
    width = WIDTH.get(typ, 1)
    if isinstance(value, dict):
        value = value.get('value')
    if typ == 'bool' or isinstance(value, bool):
        return '1.0' if value in (True, 'true', 1) else '0.0'
    if typ in ('half', 'half2', 'half3', 'half4', 'color3h', 'color4h'):
        def decode(v):
            return struct.unpack('<e', struct.pack('<H', v))[0] if isinstance(v, int) else v
        value = [decode(v) for v in value] if isinstance(value, (list, tuple)) else decode(value)
    if isinstance(value, (int, float)):
        text = repr(float(value))
        return text if width == 1 else f'{glsl_type(width)}({text})'
    if isinstance(value, str):
        if value in ('true', 'false'):
            return '1.0' if value == 'true' else '0.0'
        try:
            number = float(value)
            return repr(number) if width == 1 else f'{glsl_type(width)}({repr(number)})'
        except ValueError:
            return '0.0' if width == 1 else f'{glsl_type(width)}(0.0)'
    if isinstance(value, (list, tuple)):
        nums = [repr(float(v)) for v in value]
        if width == 1:
            return nums[0] if nums else '0.0'
        while len(nums) < width:
            nums.append('0.0')
        return f'{glsl_type(width)}({", ".join(nums[:width])})'
    return '0.0' if width == 1 else f'{glsl_type(width)}(0.0)'


def load_graph(path):
    data = path.read_bytes()
    return plistlib.loads(data[data.index(b'bplist00'):])['graph']


class Compiler:
    def __init__(self, graph):
        self.graph = graph
        self.nodes = {node['name']: node['data'] for node in graph['nodes']}
        self.incoming = {}
        for edge in graph['edges']:
            self.incoming.setdefault(edge['to']['attachment'], {})[edge['to']['name']] = edge['from']
        self.lines = []
        self.memo = {}
        self.temps = 0
        self.textures = []
        self.uniforms = []
        self.samplers = {}
        self.address = {}
        self.kinds = {}
        self.cube_samplers = set()
        self.view_channels = set()
        for node, data in self.nodes.items():
            if data.get('value') != 'ND_realitykit_geometrymodifier_2_0_vertexshader':
                continue
            ports = self.incoming.get(node, {})
            if 'modelPositionOffset' in ports:
                continue
            for channel, link in ports.items():
                source = link['attachment']
                if self.nodes.get(source, {}).get('value') == 'ND_convert_vector3_vector4':
                    source = self.incoming.get(source, {}).get('in', {}).get('attachment')
                if self.nodes.get(source, {}).get('value') == 'ND_realitykit_viewdirection_vector3':
                    self.view_channels.add(channel)

    def sanitize(self, name):
        return re.sub(r'[^0-9A-Za-z_]', '_', name)

    def constant_raw(self, node, port):
        src = self.incoming.get(node, {}).get(port)
        if not src or src['attachment'] not in self.nodes:
            return None
        raw = self.nodes[src['attachment']].get('value')
        if isinstance(raw, dict):
            raw = raw.get('value')
        return raw

    def bind_texture(self, name, kind):
        if name not in self.samplers:
            self.samplers[name] = len(self.textures)
            self.textures.append(name)
        self.kinds[name] = kind
        if kind == 'cube':
            self.cube_samplers.add('tex_' + self.sanitize(name))
        return 'tex_' + self.sanitize(name)

    def texture_kind(self, op):
        if 'Cube' in op or 'cube' in op:
            return 'cube'
        if 'Texture3D' in op:
            return '3d'
        if 'Texture2DArray' in op or 'Array' in op:
            return 'array'
        return '2d'

    def resolve_texture(self, node, op, port='file'):
        kind = self.texture_kind(op)
        file_src = self.incoming.get(node, {}).get(port)
        if file_src and file_src['attachment'] == 'Arguments':
            name = file_src['name']
        else:
            raw = self.constant_raw(node, port)
            if not isinstance(raw, str) or not raw.isdigit():
                return 'tex0', kind
            name = 'resource_' + raw
        modes = tuple(self.constant_raw(node, a+'_wrap_mode') or 'repeat' for a in 'uv')
        if kind == 'cube':
            modes = ('repeat', 'repeat')
        # One texture can be sampled at several boundaries in the same graph.
        if name in self.address and self.address[name] != modes:
            name += '__wrap_' + '_'.join(modes)
        self.address[name] = modes
        return self.bind_texture(name, kind), kind

    def temp(self, expr, width):
        name = f't{self.temps}'
        self.temps += 1
        self.lines.append(f'    {glsl_type(width)} {name} = {expr};')
        return name, width

    def cast(self, name, src, dst):
        if src == dst:
            return name
        if dst == 1:
            return f'({name}).x' if src > 1 else name
        if src == 1:
            return f'{glsl_type(dst)}({name})'
        if src > dst:
            return f'({name}).{"xyzw"[:dst]}' if dst > 1 else f'({name}).x'
        parts = [f'({name}).{"xyzw"[i]}' if i < src else '0.0' for i in range(dst)]
        return f'{glsl_type(dst)}({", ".join(parts)})'

    def input_value(self, node, port, default='0.0', width=1):
        src = self.incoming.get(node, {}).get(port)
        if not src:
            return default, width
        if src['attachment'] == 'Arguments':
            return self.argument(src['name'], src.get('type') or 'float')
        return self.eval_node(src['attachment'], src.get('name') or 'out')

    def argument(self, name, typ):
        key = 'arg_' + re.sub(r'\W', '_', name)
        width = WIDTH.get(typ, 1)
        if typ == 'asset':
            if name not in self.samplers:
                self.samplers[name] = len(self.textures)
                self.textures.append(name)
            return key, 0
        if key not in {item[0] for item in self.uniforms}:
            self.uniforms.append((key, width, name))
        return key, width

    def eval_node(self, node, port='out'):
        memo_key = (node, port)
        if memo_key in self.memo:
            return self.memo[memo_key]
        data = self.nodes.get(node)
        if data is None:
            if node == 'Arguments':
                result = self.argument(port, 'float')
            else:
                result = ('0.0', 1)
            self.memo[memo_key] = result
            return result
        value = data.get('value')
        if not isinstance(value, str) or not value.startswith('ND_'):
            typ = data.get('type') or 'float'
            result = self.temp(literal(value, typ), WIDTH.get(typ, 1))
            self.memo[memo_key] = result
            return result
        result = self.emit(node, value, port)
        self.memo[memo_key] = result
        return result

    def binop(self, node, op, width_hint=None):
        a, aw = self.input_value(node, 'in1', '0.0', 1)
        b, bw = self.input_value(node, 'in2', '0.0', 1)
        width = max(aw, bw, width_hint or 1)
        return self.temp(f'({self.cast(a, aw, width)} {op} {self.cast(b, bw, width)})', width)

    def emit(self, node, op, port):
        if op.startswith('ND_convert_') or op.startswith('ND_convert'):
            src, width = self.input_value(node, 'in', '0.0', 1)
            dst = 1
            for token, size in (('half4', 4), ('float4', 4), ('vector4', 4), ('color4', 4), ('half3', 3), ('float3', 3), ('vector3', 3), ('color3', 3), ('half2', 2), ('float2', 2), ('vector2', 2)):
                if op.endswith(token) or token in op.split('_')[-1]:
                    dst = size
                    break
            if op.endswith('_half') or op.endswith('_float') or op.endswith('_integer') or op.endswith('_boolean'):
                dst = 1
            return self.temp(self.cast(src, width, dst), dst)
        if op.startswith('ND_swizzle_'):
            src, width = self.input_value(node, 'in', '0.0', 1)
            channels, cw = self.input_value(node, 'channels', '0.0', 1)
            # channel strings are constants; recover from the source node when possible
            spec = self.incoming.get(node, {}).get('channels')
            text = 'x'
            if spec and spec['attachment'] in self.nodes:
                raw = self.nodes[spec['attachment']].get('value')
                if isinstance(raw, dict):
                    raw = raw.get('value')
                if isinstance(raw, str):
                    text = raw
            text = ''.join(ch for ch in text if ch in 'xyzwrgba') or 'x'
            text = text.replace('r', 'x').replace('g', 'y').replace('b', 'z').replace('a', 'w')
            limit = 'xyzw'[max(width, 1) - 1]
            text = ''.join(ch if 'xyzw'.index(ch) < width else limit for ch in text)
            dst = len(text)
            base = self.cast(src, width, max(width, 4 if 'w' in text else width))
            if width == 1:
                expr = text[0] and src
                if dst == 1:
                    return self.temp(src, 1)
                return self.temp(f'{glsl_type(dst)}({src})', dst)
            picked = f'({base}).{text}'
            return self.temp(picked, dst)
        if op.startswith('ND_combine'):
            parts = []
            for port_name in ('in1', 'in2', 'in3', 'in4', 'in'):
                if port_name in self.incoming.get(node, {}):
                    value, width = self.input_value(node, port_name)
                    parts.append(self.cast(value, width, 1) if width != 1 else value)
            if not parts:
                parts = ['0.0']
            width = min(4, max(2, len(parts)))
            while len(parts) < width:
                parts.append('0.0')
            return self.temp(f'{glsl_type(width)}({", ".join(parts[:width])})', width)
        if op.startswith('ND_separate') or op.startswith('ND_extract_'):
            src, width = self.input_value(node, 'in', '0.0', 1)
            index = {'out': 0, 'outx': 0, 'outy': 1, 'outz': 2, 'outw': 3, 'outr': 0, 'outg': 1, 'outb': 2, 'outa': 3}.get(port, 0)
            if port.startswith('out') and port[3:].isdigit():
                index = int(port[3:])
            if op.startswith('ND_extract_'):
                index = int(self.constant_raw(node, 'index') or 0)
            if width == 1:
                return src, 1
            return self.temp(f'({src}).{"xyzw"[min(index, width - 1)]}', 1)
        if op.startswith('ND_add_'):
            return self.binop(node, '+')
        if op.startswith('ND_subtract_'):
            return self.binop(node, '-')
        if op.startswith('ND_multiply_'):
            if op.endswith('FA') or 'FA' in op:
                a, aw = self.input_value(node, 'in1', '0.0', 1)
                b, bw = self.input_value(node, 'in2', '1.0', 1)
                width = max(aw, 1)
                return self.temp(f'({self.cast(a, aw, width)} * {self.cast(b, bw, 1)})', width)
            return self.binop(node, '*')
        if op.startswith('ND_divide_'):
            return self.binop(node, '/')
        if op.startswith('ND_mix_'):
            a, aw = self.input_value(node, 'bg', '0.0', 1)
            if a == '0.0':
                a, aw = self.input_value(node, 'in1', '0.0', 1)
            b, bw = self.input_value(node, 'fg', '0.0', 1)
            if b == '0.0':
                b, bw = self.input_value(node, 'in2', '0.0', 1)
            m, mw = self.input_value(node, 'mix', '0.0', 1)
            width = max(aw, bw)
            return self.temp(f'mix({self.cast(a, aw, width)}, {self.cast(b, bw, width)}, {self.cast(m, mw, 1)})', width)
        if op.startswith('ND_clamp_'):
            src, width = self.input_value(node, 'in', '0.0', 1)
            lo, lw = self.input_value(node, 'low', '0.0', 1)
            hi, hw = self.input_value(node, 'high', '1.0', 1)
            return self.temp(f'clamp({src}, {self.cast(lo, lw, width)}, {self.cast(hi, hw, width)})', width)
        if op.startswith('ND_ifequal_') or op.startswith('ND_ifgreater_'):
            a, aw = self.input_value(node, 'value1', '0.0', 1)
            b, bw = self.input_value(node, 'value2', '0.0', 1)
            yes, yw = self.input_value(node, 'in1', '0.0', 1)
            no, nw = self.input_value(node, 'in2', '0.0', 1)
            width = max(yw, nw, 1)
            cmp = '==' if 'equal' in op else '>'
            left = self.cast(a, aw, 1)
            right = self.cast(b, bw, 1)
            return self.temp(f'(({left} {cmp} {right}) ? {self.cast(yes, yw, width)} : {self.cast(no, nw, width)})', width)
        if op.startswith('ND_dotproduct_'):
            a, aw = self.input_value(node, 'in1', '0.0', 1)
            b, bw = self.input_value(node, 'in2', '0.0', 1)
            width = max(aw, bw)
            if width == 1:
                return self.temp(f'({a} * {b})', 1)
            return self.temp(f'dot({self.cast(a, aw, width)}, {self.cast(b, bw, width)})', 1)
        if op in ('ND_time_float',):
            return 'u_time', 1
        if op.startswith('ND_texcoord_'):
            width = 2 if op.endswith('vector2') else 3 if op.endswith('vector3') else 4
            raw = self.constant_raw(node, 'index')
            index = int(raw) if isinstance(raw, (int, float)) else 0
            if index <= 0:
                return self.temp(self.cast('v_uv', 2, width), width)
            name = f'v_uv{index}' if index <= 6 else 'v_uv'
            # Unit directions are nonlinear: reconstruct after position interpolation.
            if f'uv{index}' in self.view_channels:
                return self.temp(self.cast('vec4(normalize(u_camera - v_world), 0.0)', 4, width), width)
            src = 2 if name == 'v_uv' else 4
            return self.temp(self.cast(name, src, width), width)
        if op.startswith('ND_position_'):
            return 'v_world', 3
        if op.startswith('ND_normal_'):
            return 'normalize(v_normal)', 3
        if op.startswith('ND_realitykit_viewdirection_'):
            return 'normalize(u_camera - v_world)', 3
        if op.startswith('ND_realitykit_cameraposition_'):
            return 'u_camera', 3
        if op.startswith('ND_realitykit_oneminus_'):
            src, width = self.input_value(node, 'in', '0.0', 1)
            return self.temp(f'(1.0 - {src})', width)
        if op.startswith('ND_realitykit_fractional_') or op.startswith('ND_realitykit_fraction'):
            src, width = self.input_value(node, 'in', '0.0', 1)
            return self.temp(f'fract({src})', width)
        if op.startswith('ND_realitykit_step_'):
            edge, ew = self.input_value(node, 'in1', '0.0', 1)
            src, width = self.input_value(node, 'in2', '0.0', 1)
            return self.temp(f'step({self.cast(edge, ew, width)}, {src})', width)
        if op.startswith('ND_normalize_'):
            src, width = self.input_value(node, 'in', '0.0', 1)
            return self.temp(f'normalize({src})', width)
        if op.startswith('ND_magnitude_'):
            src, width = self.input_value(node, 'in', '0.0', 1)
            return self.temp(src if width == 1 else f'length({src})', 1)
        if op.startswith('ND_absval_'):
            src, width = self.input_value(node, 'in', '0.0', 1)
            return self.temp(f'abs({src})', width)
        if op.startswith('ND_sin_'):
            src, width = self.input_value(node, 'in', '0.0', 1)
            if src == '0.0':
                src, width = self.input_value(node, 'x', '0.0', 1)
            return self.temp(f'sin({src})', width)
        if op.startswith('ND_MTL_exp2_'):
            src, width = self.input_value(node, 'x', '0.0', 1)
            if src == '0.0':
                src, width = self.input_value(node, 'in', '0.0', 1)
            return self.temp(f'exp2({src})', width)
        if op.startswith('ND_MTL_select_'):
            a, aw = self.input_value(node, 'a', '0.0', 1)
            b, bw = self.input_value(node, 'b', '0.0', 1)
            c, cw = self.input_value(node, 'c', '0.0', 1)
            width = max(aw, bw)
            return self.temp(f'(({self.cast(c, cw, 1)} != 0.0) ? {self.cast(b, bw, width)} : {self.cast(a, aw, width)})', width)
        if op.startswith('ND_realitykit_logical_and'):
            a, aw = self.input_value(node, 'in1', '0.0', 1)
            b, bw = self.input_value(node, 'in2', '0.0', 1)
            return self.temp(f'(({self.cast(a, aw, 1)} != 0.0 && {self.cast(b, bw, 1)} != 0.0) ? 1.0 : 0.0)', 1)
        if op.startswith('ND_remap_'):
            src, width = self.input_value(node, 'in', '0.0', 1)
            lo, _ = self.input_value(node, 'inlow', '0.0', 1)
            hi, _ = self.input_value(node, 'inhigh', '1.0', 1)
            olo, _ = self.input_value(node, 'outlow', '0.0', 1)
            ohi, _ = self.input_value(node, 'outhigh', '1.0', 1)
            return self.temp(f'({olo} + ({src} - {lo}) * ({ohi} - {olo}) / max({hi} - {lo}, 1e-5))', width)
        if op.startswith('ND_rotate3d_'):
            src, width = self.input_value(node, 'in', '0.0', 3)
            amount, _ = self.input_value(node, 'amount', '0.0', 1)
            axis, aw = self.input_value(node, 'axis', 'vec3(0.0, 1.0, 0.0)', 3)
            amount = f'radians({amount})'
            axis = self.cast(axis, aw, 3)
            src3 = self.cast(src, width, 3)
            return self.temp(
                f'({src3} * cos({amount}) + cross({axis}, {src3}) * sin({amount}) + {axis} * dot({axis}, {src3}) * (1.0 - cos({amount})))',
                3,
            )
        if op.startswith('ND_realitykit_head_transform'):
            return 'u_camera', 3
        if op.startswith('ND_realitykit_light_spill_specular'):
            normal, nw = self.input_value(node, 'normal', 'v_normal', 3)
            direction, dw = self.input_value(node, 'unreflected_direction', 'u_camera - v_world', 3)
            return self.temp(f'vec3(pow(max(dot(normalize({self.cast(normal, nw, 3)}), normalize(-{self.cast(direction, dw, 3)})), 0.0), 16.0))', 3)
        if op.startswith('ND_realitykit_light_spill_'):
            uv, uw = self.input_value(node, 'attenuationUV', 'v_uv', 2)
            sampler, _ = self.resolve_texture(node, 'ND_RealityKitTexture2D_color3', 'attenuationMap')
            return self.temp(f'texture({sampler}, {self.cast(uv, uw, 2)}).rgb', 3)
        if op.startswith('ND_cos_'):
            src, width = self.input_value(node, 'in', '0.0', 1)
            return self.temp(f'cos({src})', width)
        if op.startswith('ND_tan_'):
            src, width = self.input_value(node, 'in', '0.0', 1)
            return self.temp(f'tan({src})', width)
        if op.startswith('ND_contrast_'):
            src, width = self.input_value(node, 'in', '0.0', 1)
            amount, aw = self.input_value(node, 'amount', '1.0', 1)
            return self.temp(f'(({src} - 0.5) * {self.cast(amount, aw, 1)} + 0.5)', width)
        if op.startswith('ND_rotate2d_'):
            src, width = self.input_value(node, 'in', '0.0', 2)
            amount, _ = self.input_value(node, 'amount', '0.0', 1)
            src2 = self.cast(src, width, 2)
            amount = f'radians({amount})'
            return self.temp(f'vec2({src2}.x * cos({amount}) - {src2}.y * sin({amount}), {src2}.x * sin({amount}) + {src2}.y * cos({amount}))', 2)
        if op.startswith('ND_realitykit_surface_screen_position'):
            return self.temp('screen_position(v_world)', 4)
        if op.startswith('ND_realitykit_light_spill_specular'):
            normal, nw = self.input_value(node, 'normal', 'v_normal', 3)
            direction, dw = self.input_value(node, 'unreflected_direction', 'u_camera - v_world', 3)
            return self.temp(f'vec3(pow(max(dot(normalize({self.cast(normal, nw, 3)}), normalize(-{self.cast(direction, dw, 3)})), 0.0), 16.0))', 3)
        if op.startswith('ND_floor_'):
            src, width = self.input_value(node, 'in', '0.0', 1)
            return self.temp(f'floor({src})', width)
        if op.startswith('ND_sqrt_'):
            src, width = self.input_value(node, 'in', '0.0', 1)
            return self.temp(f'sqrt(max({src}, {glsl_type(width)}(0.0)))', width)
        if op.startswith('ND_power_') or op.startswith('ND_MTL_powr_'):
            x, y = ('x', 'y') if op.startswith('ND_MTL_powr_') else ('in1', 'in2')
            a, aw = self.input_value(node, x, '1.0', 1)
            b, bw = self.input_value(node, y, '1.0', 1)
            width = max(aw, bw)
            return self.temp(f'pow(max({self.cast(a, aw, width)}, {glsl_type(width)}(0.0)), {self.cast(b, bw, width)})', width)
        if op.startswith('ND_MTL_min3_'):
            values = [self.input_value(node, p) for p in ('x', 'y', 'z')]
            width = max(w for _, w in values)
            x, y, z = (self.cast(v, w, width) for v, w in values)
            return self.temp(f'min(min({x}, {y}), {z})', width)
        if op.startswith('ND_min_') or op.startswith('ND_MTL_min_'):
            a, aw = self.input_value(node, 'in1', '0.0', 1)
            b, bw = self.input_value(node, 'in2', '0.0', 1)
            width = max(aw, bw)
            return self.temp(f'min({self.cast(a, aw, width)}, {self.cast(b, bw, width)})', width)
        if op.startswith('ND_max_'):
            a, aw = self.input_value(node, 'in1', '0.0', 1)
            b, bw = self.input_value(node, 'in2', '0.0', 1)
            width = max(aw, bw)
            return self.temp(f'max({self.cast(a, aw, width)}, {self.cast(b, bw, width)})', width)
        if op.startswith('ND_MTL_fma_'):
            a, aw = self.input_value(node, 'in1', '0.0', 1)
            if a == '0.0':
                a, aw = self.input_value(node, 'a', '0.0', 1)
            b, bw = self.input_value(node, 'in2', '0.0', 1)
            if b == '0.0':
                b, bw = self.input_value(node, 'b', '0.0', 1)
            c, cw = self.input_value(node, 'in3', '0.0', 1)
            if c == '0.0':
                c, cw = self.input_value(node, 'c', '0.0', 1)
            width = max(aw, bw, cw)
            return self.temp(f'({self.cast(a, aw, width)} * {self.cast(b, bw, width)} + {self.cast(c, cw, width)})', width)
        if op.startswith('ND_RealityKitImageInfo_'):
            sampler, kind = self.resolve_texture(node, op)
            if port == 'num_mip_levels' or port == 'out':
                return self.temp(f'float(textureQueryLevels({sampler}))', 1)
            return self.temp('vec2(textureSize(%s, 0))' % sampler if kind != 'cube' else 'vec2(textureSize(%s, 0).xy)' % sampler, 2)
        if 'Texture' in op or op.startswith('ND_RealityKitTexture'):
            sampler, kind = self.resolve_texture(node, op)
            uv, uw = self.input_value(node, 'texcoord', 'v_uv', 2)
            if kind == 'cube' or kind == '3d':
                coord = self.cast(uv, uw, 3)
            elif kind == 'array':
                layer, lw = self.input_value(node, 'index', '0.0', 1)
                coord = f'vec3({self.cast(uv, uw, 2)}, {self.cast(layer, lw, 1)})'
            else:
                coord = self.cast(uv, uw, 2)
                # World XZ ice atlases use the opposite row origin to mesh UVs.
                # Keep the normal, roughness and illumination footprints aligned.
                if re.fullmatch(r'tex_ice[A-Z]\w*Map', sampler):
                    coord = f'({coord} * vec2(1., -1.) + vec2(0., 1.))'
            lod_src = self.incoming.get(node, {}).get('lod')
            if lod_src or 'LOD' in op:
                lod, lw = self.input_value(node, 'lod', '0.0', 1)
                sample = f'textureLod({sampler}, {coord}, {self.cast(lod, lw, 1)})'
            else:
                sample = f'texture({sampler}, {coord})'
            if 'color3' in op:
                return self.temp(f'{sample}.rgb', 3)
            if op.endswith('vector4') or 'color4' in op:
                return self.temp(sample, 4)
            return self.temp(sample, 4)
        if op.startswith('ND_UsdPrimvarReader_') or op.startswith('ND_geompropvalue_'):
            width = 2 if 'vector2' in op else 3 if 'vector3' in op else 4 if 'vector4' in op else 1
            raw = self.constant_raw(node, 'varname')
            name = raw if isinstance(raw, str) else ''
            source, src_width = {
                'st': ('v_uv', 2), 'uv0': ('v_uv', 2), 'uv1': ('v_uv1', 4), 'uv2': ('v_uv2', 4),
                'uv3': ('v_uv3', 4), 'uv4': ('v_uv4', 4), 'uv5': ('v_uv5', 4), 'uv6': ('v_uv6', 4),
                'displayColor': ('v_color', 3), 'emitterUV': ('v_emitter', 2), 'attenuationUV': ('v_atten', 2),
            }.get(name, ('v_uv', 2))
            return self.temp(self.cast(source, src_width, width), width)
        if op.startswith('ND_smoothstep_'):
            a, aw = self.input_value(node, 'low', '0.0', 1)
            b, bw = self.input_value(node, 'high', '1.0', 1)
            x, xw = self.input_value(node, 'in', '0.0', 1)
            width = max(xw, 1)
            return self.temp(f'smoothstep({self.cast(a, aw, width)}, {self.cast(b, bw, width)}, {self.cast(x, xw, width)})', width)
        if op.startswith('ND_modulo_') or op.startswith('ND_MTL_fmod_'):
            a, aw = self.input_value(node, 'in1', '0.0', 1)
            b, bw = self.input_value(node, 'in2', '1.0', 1)
            width = max(aw, bw)
            return self.temp(f'mod({self.cast(a, aw, width)}, {self.cast(b, bw, width)})', width)
        if op.startswith('ND_realitykit_reflect_'):
            src, width = self.input_value(node, 'in', '0.0', 3)
            normal, nw = self.input_value(node, 'normal', 'v_normal', 3)
            return self.temp(f'reflect({self.cast(src, width, 3)}, normalize({self.cast(normal, nw, 3)}))', 3)
        if op in ('ND_realitykit_unlit_surfaceshader', 'ND_realitykit_geometrymodifier_2_0_vertexshader'):
            return '0.0', 1
        raise KeyError(op)

    def surface(self):
        node = next(name for name, data in self.nodes.items() if data.get('value') == 'ND_realitykit_unlit_surfaceshader')
        color, cw = self.input_value(node, 'color', 'vec3(1.0)', 3)
        opacity, ow = self.input_value(node, 'opacity', '1.0', 1)
        return self.cast(color, cw, 3), self.cast(opacity, ow, 1)

    def geometry(self):
        node = next((name for name, data in self.nodes.items() if data.get('value') == 'ND_realitykit_geometrymodifier_2_0_vertexshader'), None)
        if not node:
            return 'vec3(0.0)', ''
        offset, width = self.input_value(node, 'modelPositionOffset', 'vec3(0.0)', 3)
        writes = []
        for i in range(7):
            key = f'uv{i}'
            if key in self.incoming.get(node, {}):
                size = 4 if i else 2
                value, n = self.input_value(node, key, '0.0', size)
                writes.append(f'    v_uv{i or ""} = {self.cast(value, n, size)};')
        return self.cast(offset, width, 3), '\n'.join(writes)


def emit_sources(graph, night_gain=1.0):
    compiler = Compiler(graph)
    color, opacity = compiler.surface()
    offset, writes = compiler.geometry()
    body = '\n'.join(compiler.lines)
    arg_fields = f'    vec4 slot[{max(1, len(compiler.uniforms))}];'
    sampler_types = {'2d': 'sampler2D', 'cube': 'samplerCube', '3d': 'sampler3D', 'array': 'sampler2DArray'}
    sampler_decls = '\n'.join(
        f'layout(set = 0, binding = {index + 2}) uniform {sampler_types.get(compiler.kinds.get(name, "2d"), "sampler2D")} tex_{compiler.sanitize(name)};'
        for index, name in enumerate(compiler.textures)
    )
    common = f'''#version 450
layout(set = 0, binding = 0) uniform Frame {{
    mat4 view_proj;
    vec4 camera_time;
    vec4 tod;
}} frame;
layout(set = 0, binding = 1) uniform Args {{
{arg_fields}
}} args;
{sampler_decls}
layout(set = 0, binding = {len(compiler.textures) + 2}) uniform sampler2D tex0;
#define u_time frame.camera_time.w
#define u_camera frame.camera_time.xyz
'''
    # rewrite arg and texture names used in body
    frag_body = body
    vert_body = body
    for index, (key, width, name) in enumerate(compiler.uniforms):
        access = f'args.slot[{index}]' if width == 4 else f'args.slot[{index}].{"xyzw"[:width]}' if width > 1 else f'args.slot[{index}].x'
        frag_body = re.sub(rf'\b{key}\b', access, frag_body)
        vert_body = re.sub(rf'\b{key}\b', access, vert_body)
    vert = common + f'''
layout(location = 0) in vec3 in_pos;
layout(location = 1) in vec3 in_normal;
layout(location = 2) in vec2 in_uv;
layout(location = 3) in vec4 in_uv1;
layout(location = 4) in vec4 in_uv2;
layout(location = 5) in vec4 in_uv3;
layout(location = 6) in vec4 in_uv4;
layout(location = 7) in vec4 in_uv5;
layout(location = 8) in vec4 in_uv6;
layout(location = 9) in vec3 in_color;
layout(location = 10) in vec2 in_emitter;
layout(location = 11) in vec2 in_atten;
layout(location = 0) out vec3 v_world;
layout(location = 1) out vec3 v_normal;
layout(location = 2) out vec2 v_uv;
layout(location = 3) out vec4 v_uv1;
layout(location = 4) out vec4 v_uv2;
layout(location = 5) out vec4 v_uv3;
layout(location = 6) out vec4 v_uv4;
layout(location = 7) out vec4 v_uv5;
layout(location = 8) out vec4 v_uv6;
layout(location = 9) out vec3 v_color;
layout(location = 10) out vec2 v_emitter;
layout(location = 11) out vec2 v_atten;
vec4 screen_position(vec3 world) {{
    vec4 clip = frame.view_proj * vec4(world, 1.0);
    float w = abs(clip.w) > 1e-6 ? clip.w : 1e-6;
    vec3 ndc = clip.xyz / w;
    return vec4(ndc.xy * 0.5 + 0.5, ndc.z, clip.w);
}}
void main() {{
    v_normal = in_normal;
    v_uv = in_uv;
    v_uv1 = in_uv1;
    v_uv2 = in_uv2;
    v_uv3 = in_uv3;
    v_uv4 = in_uv4;
    v_uv5 = in_uv5;
    v_uv6 = in_uv6;
    v_color = in_color;
    v_emitter = in_emitter;
    v_atten = in_atten;
    vec3 v_world_local = in_pos;
    v_world = in_pos;
{vert_body}
{writes}
    vec3 offset = {offset};
    v_world = in_pos + offset;
    gl_Position = frame.view_proj * vec4(v_world, 1.0);
}}
'''
    frag = common + f'''
layout(location = 0) in vec3 v_world;
layout(location = 1) in vec3 v_normal;
layout(location = 2) in vec2 v_uv;
layout(location = 3) in vec4 v_uv1;
layout(location = 4) in vec4 v_uv2;
layout(location = 5) in vec4 v_uv3;
layout(location = 6) in vec4 v_uv4;
layout(location = 7) in vec4 v_uv5;
layout(location = 8) in vec4 v_uv6;
layout(location = 9) in vec3 v_color;
layout(location = 10) in vec2 v_emitter;
layout(location = 11) in vec2 v_atten;
layout(location = 0) out vec4 out_color;
vec4 screen_position(vec3 world) {{
    vec4 clip = frame.view_proj * vec4(world, 1.0);
    float w = abs(clip.w) > 1e-6 ? clip.w : 1e-6;
    vec3 ndc = clip.xyz / w;
    return vec4(ndc.xy * 0.5 + 0.5, ndc.z, clip.w);
}}
void main() {{
{frag_body}
    vec3 color = {color};
    float opacity = {opacity};
    out_color = vec4(color * mix(1.0, {float(night_gain)}, frame.tod.y), opacity);
}}
'''
    surface = next(name for name, data in compiler.nodes.items() if data.get('value') == 'ND_realitykit_unlit_surfaceshader')
    opacity_raw = compiler.constant_raw(surface, 'opacity')
    opaque = opacity_raw in (None, 1, 1.0, '1', '1.0') and 'opacity' not in compiler.incoming.get(surface, {})
    if 'opacity' in compiler.incoming.get(surface, {}):
        opaque = opacity_raw in (1, 1.0, '1', '1.0')
    return vert, frag, compiler.textures, compiler.uniforms, sorted(compiler.cube_samplers), compiler.kinds, opaque, compiler.address


def input_locations(binary):
    """Reflect the surviving scalar/vector inputs of our generated GLSL."""
    words = struct.unpack(f'<{len(binary) // 4}I', binary)
    locations, inputs = {}, set()
    index = 5
    while index < len(words):
        length, opcode = divmod(words[index], 65536)
        if not length or index + length > len(words):
            raise ValueError('Invalid SPIR-V instruction')
        if opcode == 71 and words[index + 2] == 30:  # OpDecorate Location
            locations[words[index + 1]] = words[index + 3]
        if opcode == 59 and words[index + 3] == 1:  # OpVariable Input
            inputs.add(words[index + 2])
        index += length
    return {locations[i] for i in inputs if i in locations}


def compile_stages(dest, vert, frag):
    def compile_stage(stage, source):
        path = dest / ('graph.' + stage)
        path.write_text(source)
        output = path.with_suffix(path.suffix + '.spv')
        subprocess.run(['glslangValidator', '-V', '-Os', str(path), '-o', str(output)],
                       check=True, capture_output=True, text=True)
        return input_locations(output.read_bytes())

    used = compile_stage('frag', frag)
    # Unconsumed outputs can still be read locally by other nodes. Keep
    # them as private variables and let the compiler remove dead chains.
    vert = re.sub(r'layout\(location = (\d+)\) out ',
                  lambda m: m[0] if int(m[1]) in used else '', vert)
    inputs = compile_stage('vert', vert)
    if not inputs <= set(range(12)):
        raise ValueError(f'Unexpected graph vertex layout: {inputs}')
    (dest / 'graph.inputs').write_bytes(struct.pack('<H', sum(1 << i for i in inputs)))


def compile_one(path, dest):
    graph = load_graph(path)
    exposures = json.loads((ROOT / 'night_exposure.json').read_text())
    gains = [v for k, v in exposures.items() if k.split('/')[0] == dest.parent.name]
    vert, frag, textures, uniforms, cubes, kinds, opaque, address = emit_sources(graph, median(gains) if gains else 1.0)
    dest.mkdir(parents=True, exist_ok=True)
    compile_stages(dest, vert, frag)
    meta = {
        'textures': textures,
        'cubes': cubes,
        'kinds': kinds,
        'address': address,
        'opaque': opaque,
        'uniforms': [{'key': key, 'width': width, 'name': name} for key, width, name in uniforms],
    }
    (dest / 'graph.json').write_text(__import__('json').dumps(meta, indent=2))
    return textures, uniforms


def main():
    ok = 0
    failed = []
    for key, folder in SCENES.items():
        assets = EXPORT / folder / 'RealityKit' / 'assets'
        for path in sorted(assets.glob('ShaderGraph_*.compiledshadergraph')):
            dest = OUT / key / path.stem
            try:
                compile_one(path, dest)
                ok += 1
            except Exception as error:
                detail = str(error)
                if hasattr(error, 'stderr') and error.stderr:
                    detail = error.stderr.strip().splitlines()[-1]
                failed.append((key, path.name, detail[:180]))
    print('compiled', ok, 'failed', len(failed))
    for item in failed[:30]:
        print(' ', item)


if __name__ == '__main__':
    main()
