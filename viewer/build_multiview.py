"""Build separate multiview modules from the exact Batch graph sources."""
from pathlib import Path
import subprocess
import sys
import zipfile

out = Path(sys.argv[1])


def compile_stage(name, text):
    path = out / 'assets/vk/mv' / name
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text.replace('#version 450', '#version 450\n#extension GL_EXT_multiview : require'))
    binary = str(path) + '.spv'
    subprocess.run(['glslangValidator', '-V', '--target-env', 'vulkan1.1', '-Os', '--quiet', str(path), '-o', binary], check=True)
    subprocess.run(['spirv-val', '--target-env', 'vulkan1.1', binary], check=True)


with zipfile.ZipFile('v35/Horizon-Batch-base.apk') as base:
    for name in base.namelist():
        if not name.startswith(('assets/vk/graphs/Ibis/', 'assets/vk/graphs/Jellyfish/')):
            continue
        if name.endswith(('/graph.vert', '/graph.frag')):
            text = base.read(name).decode()
            declaration = 'layout(set = 0, binding = 0) uniform Frame {'
            assert declaration in text and '} frame;' in text
            text = text.replace(declaration, 'struct EyeFrame {').replace(
                '} frame;', '''    vec4 padding[10];
};
layout(std140,set=0,binding=0) uniform Frame { EyeFrame eyes[2]; };
#define frame eyes[gl_ViewIndex]''')
            compile_stage(name.removeprefix('assets/vk/graphs/'), text)

ui = Path('interaction.vert').read_text().replace(
    'layout(push_constant)', '''#extension GL_EXT_buffer_reference : require
layout(buffer_reference,std430) readonly buffer Views { mat4 matrices[8]; };
layout(push_constant)''').replace('mat4 vp; vec4 position', 'Views views; layout(offset=64) vec4 position')
compile_stage('interaction.vert', ui.replace('s.vp*', 's.views.matrices[4*gl_ViewIndex]*'))
