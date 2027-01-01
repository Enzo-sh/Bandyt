"""Evalúa JavaScript en una página abierta, por el puerto de depuración."""
import json,sys,urllib.request,socket,base64,os,struct
def _ws(url,js):
    h=url.split('/',3); host,port=h[2].split(':'); s=socket.create_connection((host,int(port)))
    s.send(f"GET /{h[3]} HTTP/1.1\r\nHost: {h[2]}\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: {base64.b64encode(os.urandom(16)).decode()}\r\nSec-WebSocket-Version: 13\r\n\r\n".encode()); 
    b=b''
    while b'\r\n\r\n' not in b: b+=s.recv(1)
    m=json.dumps({'id':1,'method':'Runtime.evaluate','params':{'expression':js,'returnByValue':True,'awaitPromise':True}}).encode(); k=os.urandom(4)
    L=len(m); hd=b'\x81'+(bytes([128|L]) if L<126 else bytes([254])+struct.pack('>H',L) if L<65536 else bytes([255])+struct.pack('>Q',L)); s.send(hd+k+bytes(c^k[i%4] for i,c in enumerate(m)))
    def rd(n):
        o=b''
        while len(o)<n: o+=s.recv(n-len(o))
        return o
    while True:
        a=rd(2); L=a[1]&127
        if L==126: L=struct.unpack('>H',rd(2))[0]
        elif L==127: L=struct.unpack('>Q',rd(8))[0]
        d=json.loads(rd(L))
        if d.get('id')==1: return d['result'].get('result',{}).get('value',d)
def evaluar(part,js):
    p=[p for p in json.load(urllib.request.urlopen('http://127.0.0.1:9333/json')) if part in p['url'] and p['type']=='page'][0]
    return _ws(p['webSocketDebuggerUrl'],js)
