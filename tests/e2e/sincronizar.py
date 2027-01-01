#!/usr/bin/env python3
"""Vincular y sincronizar con el código real de la app de Android, corriendo en Java.
Requiere Bandyt con BANDYT_SYNC_IP=127.0.0.1, python3-opencv y TELEFONO="java -cp … TelefonoKt"."""
from comun import *
import cv2, sqlite3, tempfile, threading
TEL = os.environ.get('TELEFONO', 'java -cp /opt/telefono.jar:/usr/share/java/json-android.jar TelefonoKt').split()
ESTADO = tempfile.mktemp(suffix='.json')
def tel(*a): return subprocess.run(TEL + [a[0], ESTADO, *a[1:]], capture_output=True, text=True, timeout=100).stdout.strip()
def sync(marks=[], tabs=[], send=[], shift=0):
    r = tel('sincronizar', json.dumps(marks), json.dumps(tabs), json.dumps(send), str(shift)); return json.loads(r) if r.startswith('{') else r
def capturado(marks):
    """Sincroniza a través de un intermediario, como alguien que escucha la red. Devuelve el pedido tal cual pasó."""
    from http.server import BaseHTTPRequestHandler, HTTPServer
    visto = []
    class Medio(BaseHTTPRequestHandler):
        def log_message(self, *a): pass
        def do_POST(self):
            visto.append(self.rfile.read(int(self.headers['Content-Length']))); cod, cuerpo = repetir(visto[0])
            self.send_response(cod); self.send_header('Content-Length', str(len(cuerpo))); self.end_headers(); self.wfile.write(cuerpo)
    s = HTTPServer(('127.0.0.1', 0), Medio); threading.Thread(target=s.handle_request, daemon=True).start()
    tel('sincronizar', json.dumps(marks), '[]', '[]', '0', f'127.0.0.1:{s.server_port}'); s.server_close(); return visto[0]
def repetir(pedido):
    try:
        with urllib.request.urlopen(urllib.request.Request('http://127.0.0.1:47821/sincronizar', pedido), timeout=10) as r: return r.status, r.read()
    except urllib.error.HTTPError as e: return e.code, b'{}'
def marcas(): return {u: (t, f) for u, t, f in sqlite3.connect(f'file:{DATA}/bandyt.db?mode=ro', uri=True).execute('SELECT url,title,folder FROM bookmarks')}
def puerto(): return subprocess.run(['bash', '-c', 'exec 3<>/dev/tcp/127.0.0.1/47821'], capture_output=True).returncode == 0
def leer():
    shot('codigo'); return cv2.QRCodeDetector().detectAndDecode(cv2.imread('/tmp/shots/codigo.png'))[0]
ahora = lambda: int(time.time() * 1000)

go('localhost:8123/dos', wait=1.5); key('ctrl+d', wait=.8); key('Escape'); key('ctrl+t', wait=.6)
check('sin teléfonos no abre ningún puerto', lambda: not puerto())
print('Vincular')
go('bandyt:dispositivos', wait=1); click(983, 136, wait=1); enlace = leer()
check('el código se lee con una cámara', lambda: enlace.startswith('http://127.0.0.1:47821/#') and len(enlace) == 67, 1)
pagina = urllib.request.urlopen(enlace.split('#')[0]).read().decode()
check('la página del código no lleva la clave', lambda: enlace.split('#')[1] not in pagina and 'bandyt://vincular' in pagina, 1)
malo = tel('vincular', enlace[:-4] + 'AAAA'); check('otra clave se rechaza', lambda: malo == 'rechazado', 1)
def pedir():
    out = []; h = threading.Thread(target=lambda: out.append(tel('vincular', enlace))); h.start(); return h, out
h, out = pedir(); time.sleep(3); shot('aceptar'); click(790, 455); h.join(20)
check('se acepta en la PC y queda vinculado', lambda: out and out[0].startswith('vinculado con'), 2)
otra = tel('vincular', enlace); check('el código sirve una sola vez', lambda: otra == 'rechazado', 1)
check('la clave queda solo para tu usuario', lambda: oct(os.stat(f'{DATA}/sincronizacion.json').st_mode)[-3:] == '600', 1)
print('Sincronizar')
T = [{'u': 'https://tel.ejemplo.com/', 't': 'Pestaña del teléfono'}]
r = sync([{'u': 'https://receta.ejemplo.com/', 't': 'Receta', 'f': 'Cocina', 'a': ahora() - 5000}], T)
check('llega el marcador del teléfono', lambda: marcas().get('https://receta.ejemplo.com/') == ('Receta', 'Cocina'))
check('el teléfono recibe el de la PC', lambda: [m['u'] for m in r['marcadores']] == ['http://localhost:8123/dos'], 1)
check('y las pestañas de la PC', lambda: any(t['u'].endswith('/dos') for t in r['pestanas']), 1); time.sleep(.5); shot('dispositivos')
dos = r['marcadores'][0]
sync([{'u': dos['u'], 'd': True, 'a': ahora()}]); check('un borrado en el teléfono se borra acá', lambda: dos['u'] not in marcas())
# Reloj del teléfono una hora atrasado: el cambio igual es el más nuevo.
sync([{'u': 'https://receta.ejemplo.com/', 't': 'Receta nueva', 'f': 'Cocina', 'a': ahora() - 3600000 + 100}], shift=-3600000)
check('corrige un reloj atrasado', lambda: marcas()['https://receta.ejemplo.com/'][0] == 'Receta nueva')
V = 'https://vieja.ejemplo.com/'
viejo = capturado([{'u': V, 't': 'Vieja', 'f': '', 'a': ahora()}]); check('un pedido pasa por la red', lambda: V in marcas())
time.sleep(.1); sync([{'u': V, 'd': True, 'a': ahora()}]); check('y después se borra', lambda: V not in marcas())
check('repetir el pedido capturado no lo trae de vuelta', lambda: repetir(viejo)[0] == 403 and V not in marcas(), 1)
print('Mandar páginas')
sync(send=[{'u': 'http://localhost:8123/tres', 't': 'Tres'}, {'u': 'javascript:alert(1)', 't': 'x'}, {'u': 'file:///etc/passwd', 't': 'x'}])
check('se abre la que mandó el teléfono', lambda: any('tres' in str(w) for w in json.load(open(f'{DATA}/sesion.json'))['windows'])); time.sleep(.3); shot('llego')
check('y no las que no son páginas web', lambda: 'passwd' not in open(f'{DATA}/sesion.json').read() and 'alert' not in open(f'{DATA}/sesion.json').read(), 1)
go('localhost:8123/tres', wait=1.5); click(900, 460, b=3, wait=.8); shot('enviar')
check('el teléfono encuentra a la PC si cambió de dirección', lambda: tel('buscar') == '127.0.0.1:47821', 4)
click(1020, 713, wait=.8)
abrir = sync()['abrir']; check('una página viaja al teléfono', lambda: [a['u'] for a in abrir] == ['http://localhost:8123/tres'], 1)
check('una sola vez', lambda: sync()['abrir'] == [], 1)
print('Quickzap desde el teléfono')
r = tel('preguntar', json.dumps({'message': 'hola desde el telefono', 'page': {'title': 'Nota', 'text': 'El cerro mide 2345 metros.'}}))
check('contesta el modelo de la PC', lambda: 'dijo: Echo: hola desde el telefono' in r and '"fin":true' in r, 1)
check('con la página del teléfono', lambda: '2345' in json.load(open('/tmp/ultimo-chat.json'))['messages'][0]['content'], 1)
def cortar():
    # Un intermediario saca la segunda parte de la respuesta: no tiene que pasar inadvertido.
    from http.server import BaseHTTPRequestHandler, HTTPServer
    class Medio(BaseHTTPRequestHandler):
        def log_message(self, *a): pass
        def do_POST(self):
            q = urllib.request.Request('http://127.0.0.1:47821/preguntar', self.rfile.read(int(self.headers['Content-Length'])))
            partes = urllib.request.urlopen(q, timeout=20).read().splitlines(True); del partes[1]
            b = b''.join(partes); self.send_response(200); self.send_header('Content-Length', str(len(b))); self.end_headers(); self.wfile.write(b)
    s = HTTPServer(('127.0.0.1', 0), Medio); threading.Thread(target=s.handle_request, daemon=True).start()
    r = tel('preguntar', json.dumps({'message': 'uno dos tres cuatro'}), f'127.0.0.1:{s.server_port}'); s.server_close(); return r
c = cortar(); check('si alguien quita una parte, se nota', lambda: c.startswith('{') and 'cortada' in c, 1)
print('Desvincular')
go('bandyt:dispositivos', wait=1); click(1020, 211, wait=.7); shot('desvincular'); click(780, 455, wait=1.5)
check('deja de sincronizar y cierra el puerto', lambda: not puerto())
end()
