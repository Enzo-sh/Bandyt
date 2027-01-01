#!/usr/bin/env python3
"""Traducción de páginas con los modelos reales.
Requiere Bandyt con BANDYT_TRADUCTOR apuntando a un registro con el par en-es (por defecto, el de Mozilla)."""
from comun import *
sys.path.insert(0, os.path.dirname(__file__))
from pagina import evaluar
def estado(): return json.loads(evaluar('ingles', 'estado()'))
go('localhost:8123/ingles', wait=2); shot('ingles')
antes = estado()
print('Ofrecer y traducir')
key('ctrl+shift+l', wait=.8); shot('traducir'); click(803, 250); time.sleep(.5); shot('descargando-idioma')
check('descarga el idioma y traduce lo visible', lambda: 'mañana' in estado()['h'].lower(), 40)
check('conserva el formato y los enlaces', lambda: estado()['k'] not in ('', antes['k']) and 'artículo' in estado()['p'] and estado()['mismo'])
check('no toca el código', lambda: estado()['c'] == antes['c'])
check('traduce título y campos', lambda: estado()['t'] != antes['t'] and estado()['i'] != antes['i'])
check('traduce lo que aparece después', lambda: 'tormenta' in estado()['y'], 10)
check('no traduce lo que está lejos', lambda: estado()['z'] == antes['z']); shot('traducida')
evaluar('ingles', 'scrollTo(0,1e6)'); check('y lo hace al llegar', lambda: 'página' in estado()['z'])
evaluar('ingles', 'scrollTo(0,0);k.click()'); check('los enlaces responden', lambda: evaluar('ingles', 'document.body.dataset.clic') == 'si')
print('Volver')
key('Escape'); key('ctrl+shift+l', wait=.8); shot('traducida-panel')
click(812, 260, wait=1)
check('vuelve al original exacto', lambda: {**estado(), 'y': 0} == {**antes, 'y': 0}); shot('original')
def tipos(): return [p for p in json.load(urllib.request.urlopen('http://127.0.0.1:9333/json')) if 'bandyt-traductor' in p['url']]
check('el traductor se cierra sin uso', lambda: not tipos(), 15)
print('Seguir y automatizar')
key('ctrl+shift+l', wait=.8); click(803, 250); time.sleep(.5); key('Escape')
check('sin descargar de nuevo', lambda: 'mañana' in estado()['h'].lower(), 15)
key('ctrl+r', wait=1); check('sigue traducido al recargar', lambda: 'mañana' in estado()['h'].lower(), 15)
go('localhost:8123/frances', wait=1.5); key('ctrl+shift+l', wait=.8); click(803, 250)
check('francés a español, pasando por el inglés', lambda: 'gato' in evaluar('frances', 'h.textContent'), 60); key('Escape')
print('Modelo dañado')
go('localhost:8123/dos', wait=10)
import gzip
open(f'{DATA}/traductor/en-es/model.gz', 'wb').write(gzip.compress(b'nada' * 1000))
go('localhost:8123/ingles', wait=2); key('ctrl+shift+l', wait=.8); click(803, 250, wait=3); shot('danado')
check('lo detecta y lo borra', lambda: not os.path.exists(f'{DATA}/traductor/en-es'), 10)
check('la página queda como estaba', lambda: estado()['h'] == antes['h'])
end()
