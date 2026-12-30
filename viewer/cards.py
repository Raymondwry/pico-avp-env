import sys
sys.path.insert(0,'imgtools')
from PIL import Image, ImageOps
from pathlib import Path
for scene in Path('assets/maps').iterdir():
 name=scene.name
 source=Path('reference/far/gallery16')/f'{name}false0.png'
 # The gallery's island silhouette has a gap; use the intact beach view.
 if name=='Beluga':source=Path('gles/qa/files/Belugafalse0.png')
 if not source.is_file():continue
 with Image.open(source) as img:
  frame=img.convert('RGB')
  if name=='Beluga':frame=frame.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
  ImageOps.fit(frame,(640,360)).save('assets/ui/'+name+'.jpg',quality=94)
