#!/usr/bin/env python3
"""Suspensión, memoria, cierres bruscos y uso intensivo.
Uso: estabilidad.py <orden para abrir Bandyt> <carpeta de datos>  (sitio.py en 8123)
La carpeta debe ser un perfil nuevo con freezeAfterSec=20 en preferencias.ini."""
import json, os, signal, subprocess, sys, time, urllib.request
OPEN, DATA = sys.argv[1], sys.argv[2]
def x(*a): return subprocess.run(['xdotool', *map(str, a)], capture_output=True, text=True).stdout.strip()
def key(k, w=.3): x('key', '--clearmodifiers', k); time.sleep(w)
def write(t): x('type', '--delay', 8, t); time.sleep(.15)
def go(u, w=.5): key('ctrl+l'); write(u); key('Return', w)
def tab(u, w=.5): key('ctrl+t'); go(u, w)
def main():
    out = subprocess.run(['pgrep', '-x', 'bandyt'], capture_output=True, text=True).stdout.split(); return int(out[0]) if out else 0
def tree():
    kids = {}
    for p in os.listdir('/proc'):
        if p.isdigit():
            try: s = open(f'/proc/{p}/stat').read(); kids.setdefault(int(s[s.rindex(')')+2:].split()[1]), []).append(int(p))
            except OSError: pass
    out, todo = [], [main()]
    while todo: p = todo.pop(); out.append(p); todo += kids.get(p, [])
    return out
def mem():
    n = 0
    for p in tree():
        try: r = open(f'/proc/{p}/statm').read().split(); n += int(r[1]) - int(r[2])
        except OSError: pass
    return n * 4096 / 2**20
def cpu(sec=6):
    def t():
        n = 0
        for p in tree():
            try: s = open(f'/proc/{p}/stat').read(); f = s[s.rindex(')')+2:].split(); n += int(f[11]) + int(f[12])
            except OSError: pass
        return n
    a = t(); time.sleep(sec); return (t() - a) / sec
def title(): return x('getactivewindow', 'getwindowname')
def start(): subprocess.run(OPEN, shell=True); time.sleep(6)
def say(ok, name, extra=''): print(('  bien   ' if ok else '  FALLA  ') + name + (f'  [{extra}]' if extra else ''), flush=True); global bad; bad += not ok
bad = 0

start(); base = mem(); c = cpu()
print(f'En la página de inicio: {base:.0f} MB, {c:.1f} % de un núcleo, {len(tree())} procesos')
for i in range(2, 10): tab(f'127.0.0.{i}:8123/pesada', .9)
tab('bandyt:rendimiento', 1); full = mem(); c1 = cpu()
print(f'Con 8 pestañas pesadas de fondo: {full:.0f} MB, {c1:.1f} %, {len(tree())} procesos')
time.sleep(38); c2 = cpu(); print(f'Congeladas solas (20 s): {mem():.0f} MB, {c2:.1f} %'); say(c2 < c1 * .25, 'congelar baja el procesador')
g = dict(l.split('=') for l in x('getactivewindow', 'getwindowgeometry', '--shell').splitlines())
x('mousemove', int(g['X']) + int(g['WIDTH'])//2 + 330, int(g['Y']) + 138); time.sleep(.2); x('click', 1); time.sleep(3)
if os.environ.get('CAPTURAS'): subprocess.run(['import', '-window', 'root', os.environ['CAPTURAS'] + '/suspendidas.png'])
less = mem(); print(f'Suspendidas: {less:.0f} MB, {len(tree())} procesos'); say(less < base + (full - base) * .25, 'suspender devuelve la memoria')
key('ctrl+2', 2.5); say('Pesada' in title(), 'una suspendida vuelve al elegirla', title())

time.sleep(2); os.kill(main(), signal.SIGKILL); time.sleep(2)
start(); n = len(json.load(open(f'{DATA}/sesion.json'))['windows'][0]['tabs'])
say('Pesada' in title() and n == 10, 'recupera la sesión tras un cierre brusco', f'{n} pestañas')
say(len(tree()) < 9, 'al restaurar solo carga la pestaña visible', f'{len(tree())} procesos, {mem():.0f} MB')

pid = [p for p in tree() if p != main()]
big = max(pid, key=lambda p: int(open(f'/proc/{p}/statm').read().split()[1]) - int(open(f'/proc/{p}/statm').read().split()[2]))
os.kill(big, signal.SIGKILL); time.sleep(1.5); say(main() != 0, 'si cae una página, el navegador sigue')
if os.environ.get('CAPTURAS'): subprocess.run(['import', '-window', 'root', os.environ['CAPTURAS'] + '/caida.png'])
key('F5', 2.5); say('Pesada' in title(), 'y la página se puede recargar')

for i in range(9): key('ctrl+w', .5)
tab('localhost:8123/', 1); time.sleep(2); marks = []
for r in range(4):
    for i in range(15): tab(f'localhost:8123/n/{r}-{i}', .25)
    for i in range(15): key('ctrl+w', .22)
    time.sleep(4); marks.append(mem())
print('Abrir y cerrar 60 pestañas, memoria tras cada tanda: ' + ', '.join(f'{m:.0f}' for m in marks) + ' MB')
say(marks[-1] - marks[0] < 40, 'cerrar pestañas no deja fugas'); say(main() != 0, 'sigue abierto')
key('ctrl+shift+q', 3); say(main() == 0, 'cierra por completo', f'{main()}')
sys.exit(bad > 0)
