import socket,time
with socket.socket() as server:
 server.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1)
 server.bind(('127.0.0.1',28979))
 server.listen(4)
 end=time.monotonic()+1200
 while time.monotonic()<end:
  server.settimeout(end-time.monotonic())
  conn,_=server.accept()
  with conn, open('helper/atlas/result-%d.txt'%time.time_ns(),'xb') as out:
   conn.settimeout(60)
   try:
    while out.tell()<32000000:
     data=conn.recv(65536)
     if not data:break
     out.write(data)
     out.flush()
     if b'done ' in data:break
   except OSError: pass
