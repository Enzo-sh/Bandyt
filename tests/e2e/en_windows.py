#!/usr/bin/env python3
"""Instala Bandyt en Windows y lo usa como una persona: teclado, mouse y páginas de prueba.
Uso: en_windows.py <Bandyt-windows.exe>. Las capturas salen en el registro, entre marcas, en base64."""
import base64, ctypes, io, json, os, sqlite3, subprocess, sys, time, urllib.request, winreg
from ctypes import wintypes
from PIL import ImageGrab
sys.stdout.reconfigure(encoding='utf-8')
RAIZ = os.path.dirname(os.path.abspath(__file__)); u = ctypes.windll.user32
APP = os.path.join(os.environ['LOCALAPPDATA'], 'Programs', 'Bandyt'); EXE = os.path.join(APP, 'Bandyt.exe')
DATOS = os.path.join(os.environ['LOCALAPPDATA'], 'bandyt')
ok = bad = 0
def foto(n):
    im = ImageGrab.grab(); im.thumbnail((1000, 800)); b = io.BytesIO(); im.convert('RGB').save(b, 'JPEG', quality=45)
    t = base64.b64encode(b.getvalue()).decode(); print(f'<<FOTO {n}>>'); [print(t[i:i+400]) for i in range(0, len(t), 400)]; print('<<FIN>>', flush=True)
def until(f, t):
    fin = time.time() + t
    while time.time() < fin:
        try:
            if f(): return True
        except Exception: pass
        time.sleep(.2)
    return False
def check(n, f, t=8):
    global ok, bad
    r = until(f, t); ok += r; bad += not r; print(('  bien   ' if r else '  FALLA  ') + n, flush=True)
    if not r: print('          ', titulo(), paginas()); foto('falla-' + n[:20])
    return r
def paginas():
    try: return [(p['title'], p['url']) for p in json.load(urllib.request.urlopen('http://127.0.0.1:9333/json', timeout=3)) if p['type'] == 'page']
    except Exception: return []
def ventana():
    hallada = []
    @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    def ver(h, _):
        b = ctypes.create_unicode_buffer(300); u.GetWindowTextW(h, b, 300)
        if u.IsWindowVisible(h) and b.value.endswith('Bandyt'): hallada.append((h, b.value))
        return True
    u.EnumWindows(ver, 0); return hallada[0] if hallada else (0, '')
def titulo(): return ventana()[1]
def tecla(*vk, espera=.35):
    for v in vk: u.keybd_event(v, 0, 0, 0); time.sleep(.03)
    for v in reversed(vk): u.keybd_event(v, 0, 2, 0); time.sleep(.03)
    time.sleep(espera)
class K(ctypes.Structure): _fields_ = [('vk', wintypes.WORD), ('scan', wintypes.WORD), ('flags', wintypes.DWORD), ('time', wintypes.DWORD), ('extra', ctypes.c_void_p), ('pad', ctypes.c_ulonglong)]
class I(ctypes.Structure): _fields_ = [('type', wintypes.DWORD), ('k', K)]
def escribir(t):
    for c in t:
        for f in (4, 6): u.SendInput(1, ctypes.byref(I(1, K(0, ord(c), f, 0, None, 0))), ctypes.sizeof(I)); time.sleep(.008)
    time.sleep(.3)
CTRL, ALT, SHIFT, ENTER, ESC = 0x11, 0x12, 0x10, 0x0D, 0x1B
def ir(d, espera=1.5): tecla(CTRL, ord('L')); escribir(d); tecla(ENTER, espera=espera)
def base(q): 
    c = sqlite3.connect(f'file:{DATOS}/bandyt.db?mode=ro', uri=True); r = c.execute(q).fetchall(); c.close(); return r
def valor(ruta, n=None):
    with winreg.OpenKey(winreg.HKEY_CURRENT_USER, ruta) as k: return winreg.QueryValueEx(k, n)[0]

print('Instalar')
r = subprocess.run([sys.argv[1], '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', '/TASKS=escritorio'], timeout=600).returncode
check('el instalador termina bien', lambda: r == 0 and os.path.exists(EXE), 1)
check('figura entre los navegadores', lambda: 'Bandyt' in valor(r'Software\RegisteredApplications', 'Bandyt'), 1)
CAP = r'Software\Clients\StartMenuInternet\Bandyt\Capabilities'
check('se ofrece para enlaces, correo, PDF e imágenes', lambda: valor(CAP + r'\URLAssociations', 'https') == 'BandytHTML' and valor(CAP + r'\URLAssociations', 'mailto') == 'BandytCorreo' and all(valor(CAP + r'\FileAssociations', e) == 'BandytArchivo' for e in ('.pdf', '.png', '.svg', '.webm')), 1)
check('y en «Abrir con»', lambda: all(valor(rf'Software\Classes\{e}\OpenWithProgids', p) == '' for e, p in (('.pdf', 'BandytArchivo'), ('.html', 'BandytHTML'))) and EXE in valor(r'Software\Classes\BandytArchivo\shell\open\command'), 1)
check('y en el menú Inicio', lambda: os.path.exists(os.path.join(os.environ['APPDATA'], r'Microsoft\Windows\Start Menu\Programs\Bandyt.lnk')), 1)
a = subprocess.run([EXE, '--autoprueba', '--data-dir', os.path.join(os.environ['TEMP'], 'auto')], timeout=120).returncode
check('el motor web dibuja una página', lambda: a == 0, 1)

print('Usar')
sitio = subprocess.Popen([sys.executable, os.path.join(RAIZ, 'sitio.py')], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
ia = subprocess.Popen([sys.executable, '-c', "import sys,time;sys.path.insert(0,sys.argv[1])\nfrom tests import fake_ollama as f\nreal=f.ThreadingHTTPServer\nf.ThreadingHTTPServer=lambda a,H:real(('127.0.0.1',11999),H)\nf.FakeOllama(['qwen2.5:7b','llama3.2:3b']).start();time.sleep(9999)", os.path.join(RAIZ, '..', '..', 'extras', 'quickzap')])
env = {**os.environ, 'QTWEBENGINE_REMOTE_DEBUGGING': '9333', 'BANDYT_FILTROS': 'http://localhost:8123/filtros', 'BANDYT_AMENAZAS': 'http://localhost:8123/amenazas', 'OLLAMA_HOST': 'http://127.0.0.1:11999'}
subprocess.Popen([EXE, 'http://localhost:8123/'], env=env)
check('abre con la página pedida', lambda: 'Página uno' in titulo(), 40); time.sleep(3); u.SetForegroundWindow(ventana()[0]); foto('abierto')
ir('localhost:8123/dos'); check('se escribe una dirección', lambda: 'Página dos' in titulo())
subprocess.run([EXE, 'http://localhost:8123/tres'], env=env, timeout=30); check('un enlace de otro programa llega a la misma ventana', lambda: 'Página tres' in titulo())
svg = os.path.join(os.environ['TEMP'], 'dibujo de prueba.svg'); open(svg, 'w').write('<svg xmlns="http://www.w3.org/2000/svg"><title>Dibujo abierto</title><rect width="90" height="90"/></svg>')
subprocess.run(valor(r'Software\Classes\BandytArchivo\shell\open\command').replace('%1', svg), env=env, timeout=30); check('un archivo, como lo abre Windows', lambda: 'Dibujo abierto' in titulo() or 'dibujo' in titulo())
ir('localhost:8123/diario', 3); check('bloquea anuncios', lambda: 'a:no b:no c:no d:si e:no' in titulo() and 'red:no' in titulo(), 12)
ir('localhost:8123/producto1', 6); check('guarda el texto en el historial', lambda: base("SELECT 1 FROM page_text WHERE page_text MATCH 'aconcagua'"))
tecla(CTRL, ord('T')); ir('localhost:8123/codecs', 3); print('          códecs:', titulo())
tecla(CTRL, ord('T')); ir('localhost:8123/articulo', 3); tecla(0x78, espera=2.5); foto('lectura'); tecla(0x78)
print('Quickzap')
tecla(ALT, ord('Q'), espera=9); escribir('hola desde windows'); tecla(ENTER, espera=8); foto('quickzap')
def charla(): 
    c = sqlite3.connect(f'file:{DATOS}/quickzap/quickzap.db?mode=ro', uri=True); return c.execute("SELECT content FROM messages WHERE role='assistant'").fetchall()
import glob; print('          datos:', os.listdir(os.path.join(DATOS, 'quickzap')) if os.path.isdir(os.path.join(DATOS, 'quickzap')) else 'no arrancó')
def respondio():
    for f in glob.glob(os.path.join(DATOS, 'quickzap', '*.db')):
        c = sqlite3.connect(f)
        if any('windows' in x[0] for x in c.execute("SELECT content FROM messages WHERE role='assistant'")): return True
check('contesta, con su propio Python', respondio, 15); tecla(ALT, ord('Q'))
print('Contraseñas')
ir('bandyt:claves', 2.5); foto('claves')
print('Ventana')
def rect():
    r = wintypes.RECT(); u.GetWindowRect(ventana()[0], ctypes.byref(r)); return r.left, r.top, r.right, r.bottom
area = wintypes.RECT(); u.SystemParametersInfoW(0x30, 0, ctypes.byref(area), 0); area = (area.left, area.top, area.right, area.bottom); print('          ventana', rect(), 'libre', area)
check('entra en la pantalla', lambda: rect()[0] >= area[0] and rect()[1] >= area[1] and rect()[2] <= area[2] and rect()[3] <= area[3], 1)
def clic(dx, dy):
    r = rect(); u.SetCursorPos(r[2] + dx, r[1] + dy); time.sleep(.2); u.mouse_event(2, 0, 0, 0, 0); time.sleep(.05); u.mouse_event(4, 0, 0, 0, 0); time.sleep(1.2)
antes = rect(); clic(-50, 21); print('          maximizada', rect()); foto('maximizada')
check('maximizada no tapa la barra de tareas', lambda: rect()[3] <= area[3] + 8 and rect()[2] - rect()[0] >= area[2] - area[0], 1)
clic(-50, 21); check('y vuelve a su tamaño', lambda: rect() == antes, 3)
clic(-72, 21); check('se minimiza', lambda: u.IsIconic(ventana()[0]), 3); u.ShowWindow(ventana()[0], 9); time.sleep(1)
print('Voz')
r = subprocess.run(['powershell', '-c', "Add-Type -A System.Speech; (New-Object System.Speech.Synthesis.SpeechSynthesizer).GetInstalledVoices().VoiceInfo.Culture.Name -join ' '"], capture_output=True, text=True).stdout.strip(); print('          voces de Windows:', r)
print('Cerrar')
def vivos(): return subprocess.run(['tasklist', '/FI', 'IMAGENAME eq Bandyt.exe', '/NH'], capture_output=True, text=True).stdout.count('Bandyt.exe') + subprocess.run(['tasklist', '/FI', 'IMAGENAME eq QtWebEngineProcess.exe', '/NH'], capture_output=True, text=True).stdout.count('QtWebEngineP')
def python_propio(): return 'Programs\\Bandyt\\python' in subprocess.run(['powershell', '-c', '(Get-Process python,pythonw -EA 0).Path'], capture_output=True, text=True).stdout
u.PostMessageW(ventana()[0], 0x10, 0, 0); check('al cerrar no queda nada corriendo', lambda: vivos() == 0 and not python_propio(), 15)
subprocess.Popen([EXE], env=env); check('al volver recupera las pestañas', lambda: len(json.load(open(f'{DATOS}/sesion.json', encoding='utf-8'))['windows'][0]['tabs']) >= 3 and titulo(), 20); time.sleep(3); foto('recuperada')
u.PostMessageW(ventana()[0], 0x10, 0, 0); until(lambda: vivos() == 0, 15)
print('Actualizar')
import threading, http.server, functools, hashlib, shutil
P = os.path.join(APP, 'python', 'python.exe'); W = os.path.join(APP, 'actualizador', 'windows.py')
def act(*a, **e): r = subprocess.run([P, W, *a], capture_output=True, encoding='utf-8', env={**os.environ, **e}, timeout=300); return (r.stdout + r.stderr).strip()
r1 = act('buscar', '1.0.0'); print('          ', r1); check('lee y valida la versión publicada en GitHub', lambda: r1.startswith(('nueva', 'sin-cambios')), 1)
# Un servidor propio, con otra clave, que publica este mismo instalador como 99.0.0.
T = os.path.join(os.environ['TEMP'], 'publicado'); os.makedirs(T + '/latest/download', exist_ok=True); os.makedirs(T + '/download/v99', exist_ok=True)
shutil.copy(sys.argv[1], T + '/download/v99/Bandyt-windows.exe'); suma = hashlib.sha256(open(sys.argv[1], 'rb').read()).hexdigest()
ssl = r'C:\Program Files\OpenSSL\bin\openssl.exe'; f = T + '/latest/download/version.json'
json.dump({'etiqueta': 'v99', 'linux': {'version': '99.0.0', 'archivo': 'x'}, 'windows': {'version': '99.0.0', 'archivo': 'Bandyt-windows.exe', 'sha256': suma}}, open(f, 'w'))
subprocess.run([ssl, 'genrsa', '-out', T + '/k.pem', '3072'], check=True, capture_output=True); subprocess.run([ssl, 'dgst', '-sha256', '-sign', T + '/k.pem', '-out', f + '.sig', f], check=True)
n = subprocess.run([ssl, 'rsa', '-in', T + '/k.pem', '-noout', '-modulus'], capture_output=True, text=True).stdout.split('=')[1].strip()
class Q(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *a): pass
threading.Thread(target=http.server.ThreadingHTTPServer(('127.0.0.1', 8200), functools.partial(Q, directory=T)).serve_forever, daemon=True).start()
r2 = act('buscar', '1.0.0', BANDYT_DESCARGAS='http://127.0.0.1:8200'); check('rechaza una versión con otra firma', lambda: 'firma' in r2, 1)
con_clave = f"import sys,runpy;sys.path.insert(0,r'{APP}\\actualizador');import motor;motor.CLAVE=int('{n}',16);sys.argv=['windows.py',*sys.argv[1:]];runpy.run_path(r'{W}',run_name='__main__')"
def act2(*a): r = subprocess.run([P, '-c', con_clave, *a], capture_output=True, encoding='utf-8', env={**os.environ, 'BANDYT_DESCARGAS': 'http://127.0.0.1:8200'}, timeout=300); return (r.stdout + r.stderr).strip()
r3 = act2('programa', '1.0.0'); print('          ', r3); check('descarga y comprueba la nueva', lambda: r3 == 'instalada 99.0.0', 1)
t0 = os.path.getmtime(os.path.join(APP, 'unins000.dat')); b = subprocess.Popen([EXE], env=env); until(lambda: titulo(), 20); time.sleep(4)
subprocess.Popen([os.path.join(APP, 'python', 'pythonw.exe'), W, 'reemplazar', str(b.pid)]); time.sleep(1); u.PostMessageW(ventana()[0], 0x10, 0, 0); b.wait(30)
check('se reemplaza y vuelve a abrir sola', lambda: titulo() and os.path.getmtime(os.path.join(APP, 'unins000.dat')) > t0, 120); time.sleep(4); foto('actualizada')
u.PostMessageW(ventana()[0], 0x10, 0, 0); until(lambda: vivos() == 0, 15)
print('Desinstalar')
subprocess.run([os.path.join(APP, 'unins000.exe'), '/VERYSILENT', '/SUPPRESSMSGBOXES'], timeout=120)
check('no deja el programa, pero sí tus datos', lambda: not os.path.exists(EXE) and os.path.exists(f'{DATOS}/bandyt.db'), 20)
sitio.kill(); ia.kill()
print(f'\n{ok} bien, {bad} con falla'); sys.exit(bad > 0)
