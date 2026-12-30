"""Inspect submitted frame cadence and scale independently of the startup capture."""
from pathlib import Path
from datetime import datetime
from statistics import median
import subprocess as sp,time,re,json
from PIL import Image
out=Path('vk26/final27');out.mkdir(exist_ok=True)
pkg='local.pico.horizon.vulkan'
def adb(*args,raw=False):
 return sp.check_output(['../platform-tools/adb',*args],text=not raw,timeout=30)
def sh(cmd):return adb('shell',cmd).strip()
assert 'versionCode=27 ' in sh('dumpsys package '+pkg+' |grep versionCode')
results={}
def check(name,mode):
 key=name+'/'+mode
 sh(f'input keyevent KEYCODE_WAKEUP; am start -S -W -n {pkg}/local.pico.horizon.Home --es test {key} --ez capture true')
 time.sleep(1)
 pid=sh('pidof '+pkg)
 if not pid:return False
 for i in range(14):
  time.sleep(.85)
  logs=adb('logcat','-d','--pid='+pid,'-s','Horizon','AndroidRuntime')
  (out/(name+'-'+mode+'.log')).write_text(logs)
  if 'FATAL EXCEPTION' in logs or ' E Horizon' in logs: return False
  if i%2==0:sh('input keyevent KEYCODE_WAKEUP')
  if 'first stereo frame submitted' in logs and logs.count('stereo load')>=18:break
  if i>4 and logs.strip().endswith('exit 0'):break
 m=re.search('capture (.*?/'+name+r'-(\d+)x(\d+)\.bgra)',logs)
 if not m or 'first stereo frame submitted' not in logs:return False
 frames=[]
 for line in logs.splitlines():
  if 'stereo load' not in line:continue
  t=line.split()
  frames.append((datetime.strptime(t[1],'%H:%M:%S.%f'),float(t[-1]),float(t[-3])))
 data=adb('exec-out','cat',m[1],raw=True);w,h=map(int,m.groups()[1:])
 if len(data)!=w*h*4:return False
 im=Image.frombytes('RGB',(w,h),data,'raw','BGRX').point([round(255*(i/255)**(1/2.2)) for i in range(256)]*3)
 im.save(out/(name+'-'+mode+'.jpg'),quality=96,subsampling=0)
 if max(im.convert('L').getextrema())<12:return False
 rec=dict(samples=len(frames),vrs='rates=1' in logs,capture=[w,h])
 if len(frames)>4:
  a=frames[-12:]
  rec.update(fps=round(24*(len(a)-1)/(a[-1][0]-a[0][0]).total_seconds(),1),scale=median(x[1] for x in a),load=median(x[2] for x in a))
 results[key]=rec;print(key,rec,flush=True)
 (out/'report.json').write_text(json.dumps(results,indent=2))
 return True
for scene in 'Jaguar Lobster Beluga Yak Moose Ibis Mole Wolf Hippo Jellyfish Starfish'.split():
 mode='Day' if scene=='Starfish' else 'Sky'
 for attempt in range(2):
  if check(scene,mode) and results[scene+'/'+mode]['samples']>=5:break
 else:print('Review',scene,flush=True)
