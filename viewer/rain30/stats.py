from pathlib import Path
import statistics as st
def read(name):
 rows=[list(map(int,l.split()[-3:])) for l in Path('rain30',name+'.log').read_text().splitlines() if 'rainTest ' in l]
 assert [x[0] for x in rows]==list(range(84)),len(rows)
 return rows
if __name__=='__main__':
 for name in ['baseline','corrected']:
  rows=read(name)
  for metric in (1,2):
   a=[x[metric] for x in rows]
   print(name,metric,min(a),max(a),round(st.mean(a)),round(st.pstdev(a)/st.mean(a),3),[round(st.mean(a[i:i+5])) for i in range(0,len(a),5)])
