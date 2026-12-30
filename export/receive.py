import socket,struct,threading,time,hashlib,traceback
from pathlib import Path
base=Path('environments').resolve()
base.mkdir(exist_ok=True)
def receive(c):
 r=c.makefile('rb')
 if r.readline(64)!=b'EnvExport1\n':return
 while True:
  line=r.readline(2048)
  if line==b'DONE\n':
   print("DONE",flush=True);return
  size,name=line.decode().rstrip('\n').split('\t',1)
  size=int(size)
  path=(base/name).resolve()
  if base not in path.parents or not 0<=size<=8*1024**3:raise ValueError()
  path.parent.mkdir(parents=True,exist_ok=True)
  tmp=path.with_name(path.name+'.partial')
  if path.exists() and path.stat().st_size==size:
   c.sendall(struct.pack('<q',size));continue
  off=tmp.stat().st_size if tmp.exists() else 0
  c.sendall(struct.pack('<q',off))
  with tmp.open('ab') as f:
   while off<size:
    data=r.read(min(262144,size-off))
    if not data:raise EOFError(name)
    f.write(data);off+=len(data)
  tmp.replace(path)
  h=hashlib.sha256()
  with path.open('rb') as f:
   for b in iter(lambda:f.read(1048576),b''):h.update(b)
  print(h.hexdigest(),size,name,flush=True)
def listen(port):
 with socket.socket() as s:
  s.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1)
  s.bind(('127.0.0.1',port));s.listen(2);s.settimeout(1800)
  while True:
   c,_=s.accept()
   with c:
    c.settimeout(300)
    try:
     if port==28981:receive(c)
     else:
      with open('diagnostics.log','ab',buffering=0) as f:
       while True:
        b=c.recv(4096)
        if not b:break
        f.write(b)
    except Exception:traceback.print_exc()
threading.Thread(target=listen,args=(28982,),daemon=True).start()
listen(28981)
