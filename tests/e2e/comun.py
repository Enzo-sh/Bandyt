"""Ayudas compartidas por las pruebas de interfaz. Uso de cada prueba: <guion> <carpeta de datos> <carpeta de descargas>"""
import json, os, sqlite3, subprocess, sys, time, urllib.request
DATA, DOWN = sys.argv[1], sys.argv[2]
SHOTS = os.environ.get('CAPTURAS')
S = 'http://localhost:8123'
ok = bad = 0

def x(*a): return subprocess.run(['xdotool', *map(str, a)], capture_output=True, text=True).stdout.strip()
def key(*k, wait=.35):
    for i in k: x('key', '--clearmodifiers', i); time.sleep(.08)
    time.sleep(wait)
def write(t, wait=.3): x('type', '--delay', 12, t); time.sleep(wait)
def click(px, py, b=1, wait=.4):
    g = dict(l.split('=') for l in x('getactivewindow', 'getwindowgeometry', '--shell').splitlines())
    x('mousemove', int(g['X']) + px, int(g['Y']) + py); time.sleep(.12); x('click', b); time.sleep(wait)
def pages(): return [p for p in json.load(urllib.request.urlopen('http://127.0.0.1:9333/json')) if p['type'] == 'page']
def titles(): return [p['title'] for p in pages()]
def wtitle(): return x('getactivewindow', 'getwindowname')
def db(q, *a):
    c = sqlite3.connect(f'file:{DATA}/bandyt.db?mode=ro', uri=True)
    try: return c.execute(q, a).fetchall()
    finally: c.close()
def session(): return json.load(open(f'{DATA}/sesion.json'))['windows']
def shot(n):
    if SHOTS: subprocess.run(['import', '-window', 'root', f'{SHOTS}/{n}.png'])
def until(f, t=6):
    end = time.time() + t
    while time.time() < end:
        try:
            if f(): return True
        except Exception: pass
        time.sleep(.15)
    return False
def check(name, cond, t=6):
    global ok, bad
    r = until(cond, t)
    ok += r; bad += not r
    print(('  bien   ' if r else '  FALLA  ') + name, flush=True)
    if not r: shot('falla-' + ''.join(c if c.isalnum() else '-' for c in name)[:40]); print('          título:', wtitle(), '| páginas:', titles())
    return r
def go(u, wait=.8): key('ctrl+l'); write(u); key('Return', wait=wait)
def has(t): return lambda: t in wtitle()



def end():
    print(f'\n{ok} bien, {bad} con falla')
    sys.exit(bad > 0)
