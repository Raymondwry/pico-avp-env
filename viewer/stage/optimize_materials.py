"""Specialize translated texture format checks for the Stage texture loader."""
from pathlib import Path
import concurrent.futures
import re
import subprocess
import sys
import zipfile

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


def specialize(item):
    name, code, output = item
    def run(tool, data, *args):
        return subprocess.run([tool, *args], input=data, stdout=subprocess.PIPE, check=True).stdout
    text = run('spirv-dis', code, '-').decode()
    def fold(m):
        return m[0].replace(m['fmt']+' %uint_550', '%uint_0 %uint_550')
    folded, count = XR_FORMAT.subn(fold, text)
    # Keep short shaders unchanged. Rebuilding simple programs was slower
    # in the moving-view benchmark even with fewer SPIR-V instructions.
    if count < 4:
        return 0
    source = run('spirv-as', folded.encode(), '--target-env', 'spv1.5', '-', '-o', '-')
    fast = run('spirv-opt', source, '--target-env=vulkan1.2', '--ccp', '--simplify-instructions',
               '--eliminate-dead-code-aggressive', '--redundancy-elimination', '-', '-o', '-')
    run('spirv-val', fast, '--target-env', 'vulkan1.2', '-')
    if len(fast) >= len(code):
        return 0
    if run('spirv-dis', fast, '-').count(b'OpImageSample') != text.count('OpImageSample'):
        return 0
    path = output / name
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(fast)
    return count


if __name__ == '__main__':
    with zipfile.ZipFile(sys.argv[1]) as apk:
        items = [(n, apk.read(n), Path(sys.argv[2])) for n in apk.namelist()
                 if re.fullmatch(r'assets/vk/(?:[A-Za-z0-9_-]+/)+ark_\w+\.frag\.spv', n)]
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        print('Stage specialized format tests:', sum(pool.map(specialize, items)))
