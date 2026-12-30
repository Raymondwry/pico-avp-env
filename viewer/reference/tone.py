from PIL import Image
from pathlib import Path
from statistics import median
from math import sqrt
def inv(a):
 y=(a/255)**2.2
 return ((.59*y-.03)+sqrt((.03-.59*y)**2+.56*y*(2.51-2.43*y)))/(2*(2.51-2.43*y))
for f in sorted(Path('reference').glob('*.bgra')):
 k=f.name.split('.')[0]
 im=Image.frombytes('RGBA',(640,480),f.read_bytes(),'raw','BGRA').convert('L')
 p=Image.open('gles/qa12/files/'+k+'false0.png').convert('L').transpose(Image.Transpose.FLIP_TOP_BOTTOM)
 def measure(y,z):
  a=median(im.crop((40,y,600,z)).getdata());b=median(p.crop((40,y-35,600,z-35)).getdata())
  return a,b,round(inv(a)/max(.001,inv(b)),2)
 print(k,measure(50,158),measure(350,470))
