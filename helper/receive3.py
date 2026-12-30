import socket
with socket.socket() as server:
    server.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1)
    server.bind(('127.0.0.1',28979))
    server.listen(1)
    server.settimeout(900)
    conn,_=server.accept()
    with conn, open('helper/inventory3.txt','xb') as out:
        conn.settimeout(180)
        while out.tell()<32000000:
            data=conn.recv(65536)
            if not data: break
            out.write(data)
            out.flush()
            if b'done ' in data: break
