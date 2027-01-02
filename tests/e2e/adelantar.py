#!/usr/bin/env python3
"""Inicio sin páginas de más, enlaces y pestañas que se adelantan, y Bandyt como programa del sistema.
Requiere una sesión guardada con /lento/uno, /lento/dos y /enlaces (la activa), y /tmp/abrir.sh para abrir cosas desde «otro programa»."""
from comun import *
from pagina import evaluar
def pedidos(): return json.load(urllib.request.urlopen(S + '/pedidos'))
def mover(px, py, wait=0):
    g = dict(l.split('=') for l in x('getactivewindow', 'getwindowgeometry', '--shell').splitlines())
    x('mousemove', int(g['X']) + px, int(g['Y']) + py); time.sleep(wait)
def tarda(titulo, hacer, t=5):
    a = time.time(); hacer()
    while time.time() - a < t:
        if titulo in wtitle(): return round((time.time() - a) * 1000)
        time.sleep(.01)
    return 99999
CHROME = 88; fila = lambda n: CHROME + 30 + 60 * n
print('Inicio')
mover(500, 700, .3)
check('con la sesión anterior solo carga la pestaña que se ve', lambda: pedidos() == ['/enlaces'], 1)
print('Enlaces')
mover(500, fila(0) - 1); mover(500, fila(0), 1.3)
check('pide la página al apoyar el puntero', lambda: pedidos() == ['/enlaces', '/lento/a'], 1)
con = tarda('Lenta a', lambda: x('click', 1)); time.sleep(.8); veces = pedidos().count('/lento/a'); key('alt+Left', wait=.8)
mover(500, 600, .3); mover(500, fila(1)); sin = tarda('Lenta b', lambda: x('click', 1)); key('alt+Left', wait=.8)
print(f'          con el puntero apoyado {con} ms; de un clic veloz {sin} ms')
check('abre mucho antes', lambda: con < 350 and sin > 600, .1)
check('sin pedirla dos veces', lambda: veces == 1, .1)
for n in (2, 3, 4): mover(500, fila(n) - 1); mover(500, fila(n), .6)
check('no toca salir, ni enlaces con datos, ni otros sitios', lambda: not any(t in ' '.join(pedidos()) for t in ('salir', 'borrar', 'otro')), .1)
go('localhost:8123/enlaces?estricta', wait=1); mover(500, fila(5) - 1); mover(500, fila(5), 1.3)
estricta = tarda('Lenta d', lambda: x('click', 1)); print(f'          en un sitio que no deja agregar guiones: {estricta} ms')
check('también en un sitio con reglas estrictas', lambda: estricta < 350, .1); go('localhost:8123/enlaces', wait=1)
print('Pestañas')
visitas = lambda: db("SELECT count(*) FROM urls WHERE url LIKE '%lento/uno%'")[0][0]
mover(120, 22); mover(124, 24, 1.5)
check('la despierta al apoyar el puntero', lambda: '/lento/uno' in pedidos(), 1)
check('sin anotarla en el historial', lambda: visitas() == 0, .1)
t = tarda('Lenta uno', lambda: x('click', 1)); print(f'          aparece en {t} ms')
check('y al abrirla ya está', lambda: t < 350, .1); check('recién ahí queda anotada', lambda: visitas() == 1, 3)
check('la otra sigue dormida', lambda: '/lento/dos' not in pedidos(), .1)
print('Abrir archivos desde otro programa')
def abrir(a): subprocess.Popen(['su', 'tester', '-s', '/bin/bash', '/tmp/abrir.sh', DATA, a], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
TIPOS = {'pagina.html': 'text/html', 'pagina.xhtml': 'application/xhtml+xml', 'guardada.mhtml': None, 'hoja.pdf': None, 'a.png': 'image/png', 'a.jpg': 'image/jpeg', 'a.gif': 'image/gif', 'a.webp': 'image/webp', 'a.avif': 'image/avif', 'a.svg': 'image/svg+xml',
         'v.webm': 'video/webm', 'v.ogv': 'video/ogg', 's.ogg': None, 's.flac': None, 'a.xml': None, 'a.rss': None, 'a.json': 'application/json'}
bajadas = set(os.listdir(DOWN))
for nombre, tipo in TIPOS.items():
    abrir('/tmp/tipos/' + nombre)
    def visto():
        u = [p for p in pages() if p['url'].endswith('/' + nombre)]
        if not u: return False
        r = evaluar(nombre, '[document.contentType, document.documentElement ? document.documentElement.outerHTML.length : 0]')
        return r[1] > 20 and (tipo is None or r[0] == tipo)
    check(nombre, visto, 5)
check('todo en el Bandyt que ya estaba abierto', lambda: subprocess.run(['pgrep', '-cx', 'bandyt'], capture_output=True, text=True).stdout.strip() == '1', .1)
time.sleep(1); shot('tipos'); check('ninguno terminó en descargas', lambda: set(os.listdir(DOWN)) == bajadas, .1)
abrir('mailto:ana@ejemplo.com?subject=Hola'); check('una dirección de correo', lambda: any('to=ana%40ejemplo.com' in t['url'] for v in session() for t in v['tabs']), 6)
print('Predeterminado')
CASA = '/home/nuevo'; entorno = {**os.environ, 'HOME': CASA, 'XDG_CURRENT_DESKTOP': 'X-Generic'}
def de(tipo): return subprocess.run(['xdg-mime', 'query', 'default', tipo], capture_output=True, text=True, env=entorno).stdout.strip()
check('el acceso del menú viejo se puso al día', lambda: 'application/pdf;' in open(CASA + '/.local/share/applications/bandyt.desktop').read(), 5)
PROPIO = CASA + '/.config/mimeapps.list'; COSMIC = CASA + '/.config/cosmic-mimeapps.list' # lo lleva el usuario de prueba, con otros programas ya elegidos
go('bandyt:ajustes/acerca', wait=1.5); mover(600, 600); shot('antes'); click(873, 519, wait=2); shot('predeterminado')
check('«Usar para todo» se aplica', lambda: all(de(t) == 'bandyt.desktop' for t in ('application/pdf', 'image/png', 'image/svg+xml', 'video/webm', 'text/html', 'x-scheme-handler/https', 'x-scheme-handler/mailto')), 4)
entorno['XDG_CURRENT_DESKTOP'] = 'COSMIC'
def gio(t): return subprocess.run(['gio', 'mime', t], capture_output=True, text=True, env=entorno).stdout.split('\n')[0]
check('también en COSMIC, que tiene su propia lista', lambda: 'bandyt.desktop' in gio('application/pdf') and 'bandyt.desktop' in gio('image/png'), .1)
check('lo que no es de Bandyt queda igual', lambda: 'text/plain=otro.desktop' in open(PROPIO).read() and 'inode/directory=archivos.desktop' in open(COSMIC).read(), .1)
end()
