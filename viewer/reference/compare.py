from pathlib import Path
from PIL import Image
files=sorted(Path('reference').glob('*.bgra'))
out=Image.new('RGB',(640,240*len(files)))
for i,f in enumerate(files):
 k=f.name.split('.')[0]
 im=Image.frombytes('RGBA',(640,480),f.read_bytes(),'raw','BGRA').convert('RGB')
 print(k,im.getextrema())
 out.paste(im.resize((320,240)),(0,i*240))
 out.paste(Image.open('gles/qa12/files/'+k+'false0.png').convert('RGB').transpose(Image.Transpose.FLIP_TOP_BOTTOM).resize((320,240)),(320,i*240))
out.save('reference/compare.jpg',quality=95)
