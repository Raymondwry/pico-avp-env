"""Regression checks for the Stage fragment push-constant specialization."""
import io
import struct
import unittest
import zipfile

from optimize_materials import (base_blend, fold_push, material_layouts, origin_only,
                                remove_identity_decodes, specialize_daylight)


def pack(name, sampler, dynamic=False, tod=None):
    # HZVK v7: one program, one texture, one attribute and one buffer.
    fields = [(1, 16, 1, 0, 0, 8, 0), (6, 16, 2, sampler, 8, 4, 0)]
    if dynamic:
        fields.append((1, 16, 0, 0, 16, 8, 0))
    draw = b'' if tod is None else (struct.pack('<HHHHHHHH', 0, 0, 0, 16, tod, 0xffff, 0, 4)
                                    + bytes(16 + 1 + 2 + 64))
    return (struct.pack('<4sIIIIHHH', b'HZVK', 7, 1, int(bool(draw)), 1, 0, 1, 0)
            + struct.pack('<H', len(name)) + name.encode()
            + struct.pack('<BHHB', 0, 0, 12, 1) + bytes(6)
            + struct.pack('<HH', 24, len(fields))
            + b''.join(struct.pack('<BBBBHHI', *f) for f in fields)
            + struct.pack('<HBBBIHHH', 1, 16, 0, 0, 16, 8, 0xffff, 0) + draw)


class OnDemandTests(unittest.TestCase):
    def test_only_origin_read_is_static(self):
        text = """OpMemberDecorate %_struct_2 0 Offset 0
OpMemberDecorate %_struct_4 0 Offset 0
%3 = OpTypePointer PushConstant %_struct_2
%5 = OpAccessChain %_ptr_PushConstant_v2uint %1 %uint_0
%6 = OpLoad %v2uint %5
%7 = OpSelect %v2uint %20 %21 %6
%8 = OpCompositeExtract %uint %7 0
%9 = OpCompositeExtract %uint %7 1
%10 = OpIAddCarry %_struct_3 %8 %uint_2147483648
%11 = OpCompositeExtract %uint %10 0
%12 = OpCompositeExtract %uint %10 1
%13 = OpIAdd %uint %9 %12
%14 = OpCompositeConstruct %v2uint %11 %13
%15 = OpBitcast %ulong %14
%16 = OpConvertUToPtr %_ptr_PhysicalStorageBuffer__struct_4 %15
%17 = OpAccessChain %_ptr_PhysicalStorageBuffer_v3float %16 %uint_0
%18 = OpLoad %v3float %17 Aligned 4"""
        self.assertTrue(origin_only(text))
        self.assertFalse(origin_only(text.replace('2147483648', '2147483664')))
        self.assertFalse(origin_only(text + '\n%22 = OpIAddCarry %_struct_3 %8 %uint_2147483664'))
        self.assertFalse(origin_only(text.replace('Offset 0', 'Offset 16')))

    def test_all_graph_stages_required(self):
        template = 'vec4 camera_time;\n#define u_time frame.camera_time.w\n#define u_camera frame.camera_time.xyz\n'
        graph = struct.pack('<H1sHHBH', 1, b'a', 0, 0, 0, 0) + bytes(64)
        data = struct.pack('<4sIIIII', b'HZVK', 7, 0, 0, 0, 1) + graph
        with zipfile.ZipFile(io.BytesIO(), 'w') as apk:
            for key, extra in [('A', ''), ('B', 'sin(u_time)'), ('C', 'frame.camera_time.w'), ('D', None)]:
                apk.writestr(f'assets/vk/{key}/draws.bin', data)
                apk.writestr(f'assets/vk/graphs/{key}/a/graph.vert', template)
                if extra is not None:
                    apk.writestr(f'assets/vk/graphs/{key}/a/graph.frag', template + extra)
            scenes = set()
            material_layouts(apk, scenes)
            self.assertEqual(scenes, {'A'})


class PushTests(unittest.TestCase):
    def test_shared_layout_and_water(self):
        with zipfile.ZipFile(io.BytesIO(), 'w') as apk:
            apk.writestr('assets/vk/A/draws.bin', pack('ark_base_a', 0))
            apk.writestr('assets/vk/B/draws.bin', pack('ark_base_a', 3, True))
            apk.writestr('assets/vk/C/draws.bin', pack('ark_waterPlane_a', 0))
            apk.writestr('assets/vk/D/draws.bin', pack('ark_waterBlend_a', 3))
            layouts, _ = material_layouts(apk)
        for offset in (0, 4, 8, 16, 20):
            self.assertNotIn(offset, layouts['ark_base_a'])
        self.assertEqual(layouts['ark_base_a'][24], 0)
        self.assertNotIn(8, layouts['ark_waterPlane_a'])
        self.assertEqual(layouts['ark_waterBlend_a'][8], 3)

    def test_only_direct_fixed_word_loads(self):
        text = """OpMemberDecorate %_struct_7 1 Offset 20
%_ptr_PushConstant__struct_7 = OpTypePointer PushConstant %_struct_7
%uint_0 = OpConstant %uint 0
%10 = OpAccessChain %_ptr_PushConstant_uint %3 %uint_1
%11 = OpLoad %uint %10
%12 = OpAccessChain %_ptr_PushConstant_uint %3 %4
%13 = OpLoad %uint %12"""
        for words in (None, {}, {4: 0}, {20: 5}):
            self.assertEqual(fold_push(text, words), text)
        self.assertEqual(fold_push(text, {20: 0}),
                         text.replace('OpLoad %uint %10', 'OpCopyObject %uint %uint_0'))

    def test_daylight_requires_agreement_across_draws_and_scenes(self):
        with zipfile.ZipFile(io.BytesIO(), 'w') as apk:
            apk.writestr('assets/vk/A/draws.bin', pack('ark_water_a', 0, True, 8))
            apk.writestr('assets/vk/B/draws.bin', pack('ark_tree_b', 0, True, 8))
            apk.writestr('assets/vk/C/draws.bin', pack('ark_tree_b', 0, True, 4))
            _, daylight = material_layouts(apk)
        self.assertEqual(daylight, {'ark_water_a': (16, 8), 'ark_tree_b': None})

    clock = """OpMemberDecorate %_struct_2 1 Offset 16
OpMemberDecorate %_struct_4 0 Offset 0
%float = OpTypeFloat 32
%3 = OpTypePointer PushConstant %_struct_2
%5 = OpAccessChain %_ptr_PushConstant_v2uint %1 %uint_1
%6 = OpLoad %v2uint %5
%7 = OpCompositeExtract %uint %6 0
%8 = OpCompositeExtract %uint %6 1
%9 = OpIAddCarry %_struct_3 %7 %uint_2147483656
%10 = OpCompositeExtract %uint %9 0
%11 = OpCompositeExtract %uint %9 1
%12 = OpIAdd %uint %8 %11
%13 = OpCompositeConstruct %v2uint %10 %12
%14 = OpBitcast %ulong %13
%15 = OpConvertUToPtr %_ptr_PhysicalStorageBuffer__struct_4 %14
%16 = OpAccessChain %_ptr_PhysicalStorageBuffer_float %15 %uint_0
%17 = OpLoad %float %16 Aligned 4
%18 = OpExtInst %float %1 NClamp %17 %float_0 %float_1"""

    def test_daylight_requires_exact_uniform_address(self):
        text = self.clock
        for binding in (None, (16, 4), (8, 8)):
            self.assertEqual(specialize_daylight(text, binding), text)
        result = specialize_daylight(text, (16, 8))
        self.assertTrue(result.endswith('%18 = OpCopyObject %float %float_0'))
        self.assertEqual(specialize_daylight(result, (16, 8)), result)

    def test_base_requires_complementary_weights_from_the_same_clock(self):
        text = self.clock + """
%19 = OpFSub %float %float_1 %18
%20 = OpFConvert %half %19
%21 = OpCompositeInsert %v4half %20 %80 0
%22 = OpVectorShuffle %v4half %21 %80 0 0 0 0
%23 = OpFMul %v4half %60 %22
%24 = OpFConvert %half %18
%25 = OpCompositeInsert %v4half %24 %80 0
%26 = OpVectorShuffle %v4half %25 %80 0 0 0 0
%27 = OpFMul %v4half %61 %26
%28 = OpFAdd %v4half %27 %23"""
        blend = base_blend(text, (16, 8))
        self.assertEqual((blend['day'], blend['night']), ('%23', '%27'))
        self.assertIsNone(base_blend(text, (16, 4)))
        for other in (text.replace('%float_1 %18', '%float_1 %60'),
                      text.replace('OpFConvert %half %18', 'OpFConvert %half %61'),
                      text.replace('0 0 0 0', '0 0 0 1'), text.replace('%27 %23', '%23 %27'),
                      text + '\n%29 = OpFAdd %v4half %27 %23'):
            self.assertIsNone(base_blend(other, (16, 8)))

    def test_only_identity_texture_shuffles(self):
        text = """%1 = OpFAdd %v4float %8 %9
%2 = OpImageSampleImplicitLod %v4float %10 %11
%3 = OpVectorShuffle %v4float %1 %2 4 5 6 7"""
        self.assertTrue(remove_identity_decodes(text).endswith('OpCopyObject %v4float %2'))
        for other in (text.replace('4 5 6 7', '0 1 2 7'), text.replace('OpFAdd %v4', 'OpFAdd %v3')):
            self.assertEqual(remove_identity_decodes(other), other)
