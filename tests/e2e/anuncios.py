#!/usr/bin/env python3
"""Bloqueador de anuncios: red, elementos, marcos vacíos, excepciones y reglas propias.
Requiere Bandyt con BANDYT_FILTROS=http://localhost:8123/filtros"""
from comun import *
import configparser
def prefs():
    c = configparser.ConfigParser(strict=False, interpolation=None); c.read(f'{DATA}/preferencias.ini'); return dict(c['General']) if c.has_section('General') else {}
D = 'localhost:8123/diario'
print('Listas')
check('descarga las listas', lambda: os.path.exists(f'{DATA}/filtros/espanol.txt') and os.path.getsize(f'{DATA}/filtros/anuncios.txt') > 50, 15); time.sleep(1)
print('Bloqueo')
go(D, wait=2.5); shot('diario')
check('oculta los genéricos y los propios del sitio', lambda: 'a:no b:no' in wtitle())
check('cierra el marco bloqueado', lambda: 'c:no' in wtitle())
check('deja el contenido', lambda: 'd:si' in wtitle())
check('oculta los que aparecen después', lambda: 'e:no' in wtitle())
check('corta pedidos por patrón', lambda: 'red:no' in wtitle())
print('Ocultar a mano')
click(110, 260, b=3, wait=.7); shot('menu-ocultar'); click(190, 560, wait=.8); shot('oculto')
check('clic derecho, ocultar este elemento', lambda: 'f:no' in wtitle())
key('ctrl+r', wait=2.5); check('sigue oculto al recargar', lambda: 'f:no' in wtitle() and 'd:si' in wtitle())
check('queda como regla propia', lambda: 'localhost##' in prefs().get('ownfilters', ''))
print('Excepciones')
click(226, 65, wait=.9); shot('candado'); click(515, 200, wait=2.5)
check('desactivar en un sitio deja pasar todo', lambda: 'a:si b:si' in wtitle() and 'f:si' in wtitle())
key('Escape'); go('bandyt:ajustes/anuncios', wait=1); shot('ajustes-anuncios')
check('figura en los ajustes', lambda: 'localhost' in prefs().get('filterexceptions', ''))
go(D, wait=2.5); click(226, 65, wait=.9); click(515, 200, wait=2.5)
key('Escape'); check('volver a activarlo', lambda: 'a:no b:no' in wtitle() and 'red:no' in wtitle())
end()
