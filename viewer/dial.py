import subprocess as sp, pathlib, re,time,threading
adb=str(pathlib.Path(__file__).resolve().parents[1]/'platform-tools/adb')
def shell(*args):return sp.check_output([adb,'shell',*args],text=True)
dev=re.search(r'add device \d+: (/dev/input/event\d+)\s+name:\s+"angle_sensor"',shell('getevent','-pl')).group(1)
print('Horizon crown',dev,flush=True)
p=sp.Popen([adb,'shell','timeout','3600','getevent','-l',dev],stdout=sp.PIPE,text=True)
lock=threading.Lock()
ticks=0
def listen():
 global ticks
 for line in p.stdout:
  if 'REL_WHEEL ' not in line:continue
  n=int(line.split()[-1],16)
  if n>=2**31:n-=2**32
  with lock:ticks+=max(-4,min(4,n))
threading.Thread(target=listen,daemon=True).start()
try:
 while p.poll() is None:
  time.sleep(.045)
  with lock:
   n=ticks;ticks=0
  if n:shell('am','broadcast','--async','--receiver-registered-only','-a','local.pico.horizon.DIAL','-p','local.pico.horizon.vulkan','--ei','step',str(n))
finally:p.terminate()
