"""Regression check for the visionOS 2.1 (22N580) ark_base night decode path."""
from pathlib import Path
import re
ir=Path(__file__).with_name('ark.ll').read_text()
base=ir.split('-- ark_base_Fragment:')[1].split('-- ark_treeAnimated_Vertex:')[0]
fields=re.search(r'%struct.ark_base_Uniforms = type <\{ (.*?) \}>',base)[1].split(', ')
metadata=next(l for l in base.splitlines() if '!"emissive_textureLayer2_colorScale"' in l)
names=re.findall(r'!"([^"]+)"',metadata)[1::2]
for idx,expected in [(93,'emissive_textureLayer2_colorScale'),(94,'emissive_textureLayer2_colorBias')]:
 logical=sum(' x i8]' not in x for x in fields[:idx])
 print(idx,logical,names[logical])
 assert names[logical]==expected
assert '%189 = getelementptr inbounds %struct.ark_base_Uniforms, %struct.ark_base_Uniforms addrspace(2)* %37, i64 0, i32 94' in base
assert '%191 = getelementptr inbounds %struct.ark_base_Uniforms, %struct.ark_base_Uniforms addrspace(2)* %37, i64 0, i32 93' in base
assert re.search(r'%860 = .*ark_sampleFlipbook.*i8 %264, .*<4 x float> %190, <4 x float> %192',base)
assert re.search(r'%189 = .*ark_sampleIDh.*i8 %1, .*<4 x float> %3, <4 x float> %4',base)
assert re.search(r'%63 = .*convert.*<4 x float> %4\).*\n  %64 = .*convert.*<4 x float> %3\).*\n  %65 = .*fma.v4f16\(<4 x half> %59, <4 x half> %63, <4 x half> %64\)',base)
print('ark_base layer 2: sampled RGBA * scale + bias')
