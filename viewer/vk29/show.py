from PIL import Image
import sys,re
d,path=sys.argv[1:]
w,h=map(int,re.search(r'-(\d+)x(\d+)\.bgra',path).groups())
im=Image.frombytes('RGB',(w,h),open(d+'/eye.bgra','rb').read(),'raw','BGRX')
if d.endswith(("panel","old")):im=im.point([round(255*(i/255)**(1/2.2)) for i in range(256)]*3)
im.save(d+'/full.png')
im.resize((680,630)).save(d+'/small.jpg',quality=95)
