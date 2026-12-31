#!/usr/bin/env python3
"""Video H.264, contraseñas, extensiones y Quickzap.
Requiere lo mismo que prueba.py, más un llavero (Secret Service) desbloqueado, un
Ollama en OLLAMA_HOST con el modelo que use Quickzap y marcadora.zip en Descargas."""
from comun import *

print('Video')
go('localhost:8123/video'); check('reproduce H.264 con audio AAC', has('v:640 audio:true'), 10); shot('video')

print('Contraseñas')
go('localhost:8123/entrar'); time.sleep(.8); click(60, 108); write('ana@correo.com'); key('Tab'); write('Secreta-123'); key('Return', wait=2)
check('el sitio recibe los datos', has('Sesión iniciada')); shot('guardar-clave')
g = dict(l.split('=') for l in x('getactivewindow', 'getwindowgeometry', '--shell').splitlines()); W = int(g['WIDTH'])
click(W - 67, 207, wait=2)
check('guarda la contraseña', lambda: db('select origin,username from logins') == [('http://localhost:8123', 'ana@correo.com')])
check('queda cifrada', lambda: b'Secreta' not in db('select secret from logins')[0][0] and b'Secreta-123' not in open(f'{DATA}/bandyt.db', 'rb').read() + open(f'{DATA}/bandyt.db-wal', 'rb').read())
go('localhost:8123/entrar'); check('la completa al volver', has('e:ana@correo.com:11')); shot('clave-completada')
go('localhost:8123/entrar'); time.sleep(1); key('Return', wait=2.2); shot('sin-ofrecer'); 
key('ctrl+shift+n', wait=1.5); go('localhost:8123/entrar', wait=1.5); check('en privada no se completa sola', has('Entrar')); key('ctrl+shift+w', wait=1)
go('bandyt:claves', wait=1.2); shot('claves')

print('Extensiones')
go('bandyt:extensiones', wait=1); shot('extensiones-vacia'); click(W // 2 + 340, 135, wait=2); shot('elegir-archivo')
x('mousemove', 660, 320); time.sleep(.2); x('click', 1); time.sleep(.4); x('mousemove', 805, 640); time.sleep(.2); x('click', 1); time.sleep(1.5); shot('confirmar-extension')
g = dict(l.split('=') for l in x('getactivewindow', 'getwindowgeometry', '--shell').splitlines())
click(W // 2 + 140, 462, wait=2.5); shot('extension-lista')
def ext():
    go('localhost:8123/dos', wait=1.2); return True
ext(); shot('extension-en-pagina')
def red():
    subprocess.run(['import', '-window', 'root', '-crop', '200x60+45+125', '/tmp/rojo.png']); r = subprocess.run(['convert', '/tmp/rojo.png', '-fuzz', '20%', '-fill', 'white', '+opaque', 'red', '-format', '%[fx:mean.r-mean.g]', 'info:'], capture_output=True, text=True).stdout
    return float(r) > 0.001
check('la extensión modifica la página', red)

print('Seguridad')
go('http://malo.prueba:8123/dos', wait=1.5); shot('peligro'); check('frena un sitio de la lista de peligrosos', lambda: 'Página dos' not in wtitle() and 'malo.prueba' in wtitle())
go('http://comun.prueba:8123/dos', wait=8); shot('inseguro'); check('no abre http público sin permiso', lambda: 'Página dos' not in wtitle())
click(W // 2 - 230 + 270, 498, wait=2); shot('inseguro-aceptado'); check('y lo abre si se acepta', has('Página dos'))
go('localhost:8123/programa.sh', wait=2)
check('retiene un programa descargado', lambda: db("select state from downloads where path like '%programa%'") == [('risky',)] and os.path.exists(f'{DOWN}/programa.sh.sin-confirmar') and not os.path.exists(f'{DOWN}/programa.sh'))
key('ctrl+j', wait=1); shot('riesgosa')

print('Quickzap')
key('ctrl+l'); write('donde vive el mapache', wait=.7); shot('sugerencia-ia'); key('Down'); key('Return', wait=5); shot('quickzap')
check('abre la conversación desde la barra', has('Quickzap'))
go('localhost:8123/nota', wait=1.2); key('alt+q', wait=1.5); shot('panel'); write('de que trata'); key('Return', wait=3); shot('panel-respuesta')
import glob
def chats():
    c = sqlite3.connect(f'file:{glob.glob(DATA + "/quickzap/*.db")[0]}?mode=ro', uri=True)
    return [r[0] for r in c.execute("select content from messages where role='user' order by id")]
check('recibe la pregunta', lambda: chats()[0] == 'donde vive el mapache')
check('y la conversación guarda solo la pregunta, no la página', lambda: chats()[-1] == 'de que trata')
check('la pregunta no queda en la sesión', lambda: 'donde vive' not in json.dumps(session(), ensure_ascii=False))
key('alt+q'); end()
