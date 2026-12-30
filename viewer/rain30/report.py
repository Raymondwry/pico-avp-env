from stats import read
from PIL import Image,ImageDraw,ImageFont
import statistics as st
from pathlib import Path
out=Image.new('RGB',(1120,590),'#111e28')
p=ImageDraw.Draw(out)
def text(x,y,s,n,color='#eff4f5',anchor='la'):
 p.text((x,y),s,fill=color,font=ImageFont.truetype('/System/Library/Fonts/Hiragino Sans GB.ttc',n),anchor=anchor)
text(50,26,'Mount Hood   /   雨层变化',32)
text(50,85,'PICO Space Pro   ·   同一固定机位   ·   每 50 毫秒对比一次开雨、关雨画面',19,'#aebdc9')
for v in range(5):
 y=445-70*v
 p.line((105,y,1075,y),fill='#314552')
 text(89,y,str(v*40000),15,'#aebdc9','rm')
for t in range(5):
 x=105+t*970/4.15
 text(x,470,str(t)+' s',16,'#aebdc9','mm')
for j,(key,label,color) in enumerate([('baseline','修复前','#f5a579'),('corrected','修复后','#5cddc4')]):
 a=[row[2] for row in read(key)]
 pts=[(105+i*970/83,445-v*70/40000) for i,v in enumerate(a)]
 p.line(pts,fill=color,width=4,joint='curve')
 text(385+360*j,123,f'{label}    相对波动 {st.pstdev(a)/st.mean(a):.1%}',20,color)
text(50,515,'纵轴为雨层开关前后像素的 RGB 绝对差总和，忽略每像素总差值不超过 6 的变化。',17,'#aebdc9')
text(50,546,'每条曲线包含 84 组真机画面。相对波动为标准差除以均值。',17,'#aebdc9')
out.save('rain30/result.png')
