from pathlib import Path
files=sorted(Path('native15').glob('*.spv'))
assert len(files)==24
s=Path('quad.c').read_text().split(' Feature quad')[0]
with open('modules.c','w') as f:
 print('extern int vkCreateDevice(void*,void*,void*,void**), vkCreateShaderModule(void*,void*,void*,void**);extern void vkDestroyShaderModule(void*,void*,void*);',file=f)
 print(s,file=f)
 print('''float priority=1;
 struct {U t;void*p;U flags,family,count;float*prio;} q={2,0,0,0,1,&priority};
 struct {U t;void*p;U flags,count;void*q;U layers;void*l;U ext;void*e,*features;} d={3,0,0,1,&q};
 void *device=0,*m=0;if(vkCreateDevice(dev,&d,0,&device))exit(3);
 struct {U t;void*p;U flags;unsigned long size;const void*data;} sh={16};
 int rc;''',file=f)
 for i,path in enumerate(files):
  print('static const unsigned char data%d[] __attribute__((aligned(4)))={'%i+','.join(map(str,path.read_bytes()))+'};',file=f)
  print(f'sh.data=data{i};sh.size=sizeof(data{i});rc=vkCreateShaderModule(device,&sh,0,&m);printf("{path.name} %d\\n",rc);if(rc)exit(4);vkDestroyShaderModule(device,m,0);',file=f)
 print('exit(0);}',file=f)
