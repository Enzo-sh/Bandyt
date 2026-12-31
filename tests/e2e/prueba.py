#!/usr/bin/env python3
"""Prueba de punta a punta: maneja Bandyt con teclado y mouse reales (xdotool, en X11)
y verifica el resultado en el motor, la base de datos y la sesión guardada.

Requiere: sitio.py corriendo en 8123, Bandyt abierto con QTWEBENGINE_REMOTE_DEBUGGING=9333.
Uso: prueba.py <carpeta de datos> <carpeta de descargas>"""
from comun import *

print('Navegación')
go('localhost:8123/'); check('abre una dirección local sin esquema', has('Página uno'))
click(24 + 9, 165, wait=.8); check('sigue un enlace', has('Página dos'))
key('alt+Left'); check('atrás', has('Página uno'))
key('alt+Right'); check('adelante', has('Página dos'))
check('guarda el historial', lambda: len(db("select 1 from urls where url like '%8123/dos'")) == 1)
go('localhost:4999/'); time.sleep(1); shot('error'); check('muestra error de conexión y conserva la dirección', lambda: 'localhost:4999' in json.dumps(session()), 8)
go('localhost:8123/dos'); check('se recupera después de un error', has('Página dos'))
go('localhost:8123/clave'); time.sleep(1); shot('clave'); write('ana'); key('Tab'); write('123'); key('Return'); check('autenticación HTTP', has('Adentro'))

print('Pestañas')
n = len(pages())
go('localhost:8123/'); click(24 + 48, 165, wait=1); check('target=_blank abre otra pestaña', has('Página tres'))
key('ctrl+w'); check('cerrar vuelve a la que la abrió', has('Página uno'))
check('cerrar libera la página del motor', lambda: len(pages()) == n)
key('ctrl+shift+t'); check('reabrir la cerrada', has('Página tres'))
key('ctrl+t'); check('pestaña nueva sin abrir proceso web', lambda: 'Inicio' in wtitle() and len(pages()) == n + 1)
shot('inicio')
key('ctrl+1'); check('ir a la primera', lambda: 'Inicio' not in wtitle())
key('ctrl+9'); check('ir a la última', has('Inicio'))
key('ctrl+Tab'); key('ctrl+shift+Tab'); check('recorrer con Ctrl+Tab', has('Inicio'))

print('Barra de direcciones')
key('ctrl+l'); write('dos', wait=.6); shot('sugerencias'); key('Down', 'Return'); check('elegir una sugerencia del historial', has('Página dos'))
key('ctrl+l'); write('hola mundo'); key('Return'); check('lo que no es dirección va al buscador', lambda: 'https://duckduckgo.com/?q=hola' in json.dumps(session()), 8)
go('localhost:8123/'); check('volver al sitio', has('Página uno'))

print('Buscar y zoom')
key('ctrl+f'); write('palabra', wait=.8); shot('buscar'); key('Escape')
key('ctrl+plus', 'ctrl+plus'); check('el zoom se guarda con la pestaña', lambda: any(t.get('zoom') == 1.25 for w in session() for t in w['tabs']))
key('ctrl+0')

print('Marcadores')
key('ctrl+d', wait=.6); shot('marcador'); x('key', 'ctrl+a'); write('Mi marcador'); key('Tab'); write('Pruebas'); key('Return')
check('guarda, renombra y clasifica', lambda: db('select title,folder from bookmarks') == [('Mi marcador', 'Pruebas')])
key('ctrl+shift+b'); time.sleep(.4); shot('barra-marcadores'); key('ctrl+shift+b')

print('Descargas')
go('localhost:8123/archivo'); check('descarga un archivo', lambda: os.path.getsize(f'{DOWN}/informe final.txt') == 500)
go('localhost:8123/archivo'); check('no pisa uno existente', lambda: os.path.getsize(f'{DOWN}/informe final (1).txt') == 500)
go('localhost:8123/lenta', wait=1.5); key('ctrl+j', wait=.6); shot('descargas')
check('registra el progreso y termina', lambda: db("select state,received from downloads where path like '%lenta%'") == [('done', 4000000)], 12)

print('Páginas y permisos')
key('ctrl+t'); go('localhost:8123/dialogos'); time.sleep(.8); shot('dialogo'); x('key', 'ctrl+a'); write('Enzo'); key('Return'); check('prompt() devuelve lo escrito', has('r:Enzo'))
go('localhost:8123/permiso'); time.sleep(1); shot('permiso'); click(331, 200); check('permitir notificaciones', has('p:granted'))
check('recuerda el permiso', lambda: db('select origin,type,allowed from permissions') == [('http://localhost:8123', 'notifications', 1)])
go('localhost:8123/noti'); check('la página ve el permiso concedido', has('n:granted')); shot('notificacion')
n = len(session()[0]['tabs']); go('localhost:8123/popup', wait=2.2); shot('emergente'); check('bloquea ventanas emergentes sin clic', lambda: len(session()[0]['tabs']) == n)
go('localhost:8123/rastreo'); check('bloquea rastreadores y deja pasar lo propio', has('f:no,ok'))
go('localhost:8123/codecs'); time.sleep(1); print('          códecs:', wtitle())
go('localhost:8123/pantalla'); click(500, 400, wait=1.2); shot('completa'); key('Escape', wait=.8); check('pantalla completa y vuelta', has('Pantalla'))
go('localhost:8123/salir'); time.sleep(.6); click(80, 125); write('algo'); key('ctrl+w', wait=1.2); shot('salir'); key('Escape', wait=.6); check('avisa si hay cambios sin guardar', has('Sin guardar'))
key('ctrl+w', wait=1); key('Return'); check('y permite salir igual', lambda: 'Sin guardar' not in wtitle())

print('Ventana privada')
before = db('select count(*) from visits')[0][0]
go('localhost:8123/cookie'); go('localhost:8123/cookie'); check('las cookies funcionan', has('c:v=1'))
key('ctrl+shift+n', wait=1.5); shot('privada'); check('abre una ventana privada', has('privada'))
go('localhost:8123/cookie'); check('no ve las cookies normales', lambda: wtitle().startswith('c: '))
visits = db('select count(*) from visits')[0][0]
go('localhost:8123/tres'); time.sleep(.8)
check('no deja historial', lambda: db('select count(*) from visits')[0][0] == visits)
key('ctrl+shift+w', wait=1.2); check('se cierra sola', lambda: 'privada' not in wtitle())
check('no aparece en la sesión', lambda: len(session()) == 1)

print('Páginas propias')
for k, t in (('ctrl+h', 'Historial'), ('ctrl+shift+o', 'Marcadores'), ('ctrl+comma', 'Ajustes'), ('shift+Escape', 'Rendimiento')):
    key(k, wait=.9); check(t, has(t)); time.sleep(1.2); shot(t.lower())
end()
