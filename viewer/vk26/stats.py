import sys,statistics as st,datetime
for name in sys.argv[1:]:
 d={};active={}
 for l in open(name):
  if ' I Horizon' not in l:continue
  t=l.split()[3]
  if 'vulkan scene ' in l:active[t]=l.split('scene ')[1].split()[0]
  if 'stereo load' in l and t in active:
   a=d.setdefault((active[t],t),[])
   tm=datetime.datetime.strptime(l.split()[1],'%H:%M:%S.%f')
   a.append((tm,float(l.split()[-3]),float(l.split()[-1])))
 for (key,t),a in d.items():
  if len(a)<3:continue
  if len(a)>8:a=a[2:]
  dt=(a[-1][0]-a[0][0]).total_seconds()
  if dt>0:print(key,len(a),'frames/s %.1f load %.2f scale %.2f'%(24*(len(a)-1)/dt,st.median(x[1] for x in a),st.median(x[2] for x in a)))
