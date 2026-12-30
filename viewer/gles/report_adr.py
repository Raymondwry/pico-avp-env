import os
from pathlib import Path
import json,re
os.chdir(Path(__file__).resolve().parent.parent)
names=json.loads(Path('../export/names.json').read_text())
log=Path('device-011.log').read_text()
assert 'versionCode=11 ' in log
code=Path('SourceMaterials.java').read_text()
rows=['# Horizon 0.11 · PICO Space Pro','',
'每项均为独立冷启动。通过要求为加载指定地图、GL 返回 0、帧缓冲完整、提交双眼首帧，并核对运行时 ADR 组数。','',
'|环境|入口|ADR 组数|网格分段|首帧|','|---|---|---:|---:|---|']
seen=set()
for chunk in log.split('TEST ')[1:]:
 path=chunk.split()[0]
 key,variant=path.split('/')
 assert path not in seen
 seen.add(path)
 expected=code.count('case "'+key+'/') if variant=='Night' else 0
 values=re.findall(r'adr=(\d+) parts (\d+).* err (\d+)',chunk)
 ok=values and all(int(count)==expected and err=='0' for count,n,err in values) and chunk.strip().endswith('PASS') and 'XR error' not in chunk and 'FATAL EXCEPTION' not in chunk
 rows.append(f"|{names[key]}|{variant}|{values[-1][0] if values else '—'}|{values[-1][1] if values else '—'}|{'通过' if ok else '需复查'}|")
rows+=['','## 还原范围','',
'冰岛的 ShaderGraph 中有 13 张识别出启用的夜景乘加分支。当前网格引用其中的 11 组昼夜纹理。其余 66 组使用旧版材质的 EnableADRSupport 和对应 scale、bias 参数，沿用同一乘加公式。旧版公式为推断。','',
'曝光取各场景不透明地面纹理低分辨率 mip 的亮度中位数，目标线性亮度 0.012，增益范围 1 到 128。该值是显示适配估算。ADR 表面跳过原先额外的模拟定向光和反射。木星的两组地形通过原包绑定光照和法线。','',
'本次未完整转换水面、天空、极光、植被动画或木星的计算图。首帧自检不衡量持续帧率、镜片清晰度、透视旋钮、系统 Dock 或与 visionOS 的视觉差异。']
Path('Horizon-0.11.md').write_text('\n'.join(rows)+'\n')
print(len(seen),'tested')
assert len(seen)==21 and not any('需复查' in row for row in rows)
