#!/usr/bin/env python3
"""Con otro programa adelante: se congela lo que no se ve, se pausa lo que se ve y todo vuelve al regresar.
Además, el historial por contenido y Quickzap con varias pestañas. Requiere xclock y yieldMode=always en los ajustes."""
from comun import *
from pagina import evaluar
def reloj():
    p = subprocess.Popen(['xterm', '-T', 'otro', '-geometry', '40x10+40+40', '-e', 'sleep', '999']); time.sleep(1.2); return p
def cuenta(): return int(evaluar('movida', "document.getElementById('h').textContent"))
def cpu():
    import glob
    t = 0
    for d in glob.glob('/proc/[0-9]*/stat'):
        try: a = open(d).read()
        except OSError: continue
        if 'bandyt' in a or 'QtWebEngine' in a: a = a[a.rindex(')')+2:].split(); t += int(a[11]) + int(a[12])
    return t
def gasto(s=4): a = cpu(); time.sleep(s); return (cpu() - a) / s
print('Historial por contenido')
for i in (1, 2, 3):
    if i > 1: key('ctrl+t', wait=.6)
    go(f'localhost:8123/producto{i}', wait=1); check(f'guarda el texto de la página {i}', lambda: db('SELECT count(*) FROM page_seen')[0][0] >= i, 9)
key('ctrl+t', wait=.6); go('localhost:8123/entrar', wait=5.5)
check('no guarda páginas con contraseña', lambda: not db("SELECT 1 FROM page_seen p JOIN urls u ON u.id=p.id WHERE u.url LIKE '%entrar%'"), 1)
go('bandyt:historial', wait=1.2); click(640, 120); write('garantía 32 gb', wait=1.2); shot('h1')
print('Quickzap con varias pestañas')
key('alt+q', wait=4); write('compará estas tres notebooks'); key('Return', wait=6)
def pedido(): return json.load(open('/tmp/ultimo-chat.json'))['messages'][0]['content']
check('leyó las tres', lambda: all(t in pedido() for t in ('900.000', '750.000', '820.000')), 15); shot('q2')
key('alt+q', wait=.6)
print('Otro programa adelante')
key('ctrl+t', wait=.6); go('localhost:8123/movida', wait=2); antes = gasto(); o = reloj()
check('la ventana activa es la otra', lambda: 'otro' in wtitle(), 3)
time.sleep(22); shot('pausa'); quieta = gasto(); a = cuenta(); time.sleep(1.5); b = cuenta()
print(f'          procesador: {antes:.0f} % en uso, {quieta:.1f} % en pausa; cuenta {a} -> {b}')
check('en pausa casi no gasta', lambda: quieta < antes / 8, .1)
o.kill(); time.sleep(.3); x('search', '--onlyvisible', '--class', 'bandyt', 'windowactivate'); time.sleep(1); c = cuenta(); time.sleep(1); shot('vuelve')
check('al volver sigue donde estaba', lambda: cuenta() > c >= b)
print('Lo que no se pausa')
def sigue(pagina, clic):
    key('ctrl+t', wait=.6); go('localhost:8123/' + pagina, wait=2)
    if clic: click(700, 400, wait=1.5)
    o = reloj(); time.sleep(20); n = lambda: int(evaluar(pagina, "document.getElementById('h').textContent")); a = n(); time.sleep(1.5); b = n(); o.kill(); time.sleep(.3)
    x('search', '--onlyvisible', '--class', 'bandyt', 'windowactivate'); time.sleep(.6); return b > a
m = sigue('mirando', False); check('un video que se está mirando', lambda: m, .1)
s = sigue('suena', True); check('algo que suena', lambda: s, .1)
end()
