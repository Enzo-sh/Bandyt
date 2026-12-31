#!/usr/bin/env python3
"""Impresión, extensiones que se actualizan y clave maestra. Perfil nuevo, sin llavero, con lp y lpstat simulados en PATH
(lp anota sus argumentos en /tmp/lp.txt) y BANDYT_TIENDA apuntando a sitio.py."""
from comun import *
g = dict(l.split('=') for l in x('getactivewindow', 'getwindowgeometry', '--shell').splitlines()); W = int(g['WIDTH'])
print('Impresión')
go('localhost:8123/nota', wait=1); key('ctrl+p', wait=1.5); shot('imprimir'); key('Return', wait=.5)
click(W // 2 + 157, int(os.environ.get('Y_IMPRIMIR', 500)), wait=3); shot('impreso')
check('manda el PDF a la impresora predeterminada', lambda: '-d Epson_Casa' in open('/tmp/lp.txt').read() and '%PDF' in open('/tmp/lp.txt').read())
print('Clave maestra')
go('localhost:8123/entrar', wait=1); click(60, 108); write('ana@correo.com'); key('Tab'); write('Secreta-123'); key('Return', wait=2); click(W - 67, 207, wait=1.5); shot('maestra')
write('una clave larga'); key('Tab'); write('una clave larga'); key('Return', wait=2); shot('maestra-lista')
check('guarda la contraseña cifrada con ella', lambda: db('select username from logins') == [('ana@correo.com',)] and os.path.exists(f'{DATA}/clave-maestra.json'))
print('Extensiones')
go('bandyt:extensiones', wait=1); click(600, 211); write('idhhginebdephijkfhhamdpapnbgiamd'); key('Return', wait=2.5); shot('ext-1')
key('Return', wait=.3); click(W // 2 + 160, int(os.environ.get('Y_EXT', 470)), wait=3); shot('ext-2')
key('ctrl+t'); go('localhost:8123/dos', wait=1.5); check('instala la de la tienda', has('ext1.0')); key('ctrl+w')
go('bandyt:extensiones', wait=1); shot('ext-3'); click(int(os.environ.get('X_ACT', 770)), 133, wait=4); shot('ext-4')
key('ctrl+t'); go('localhost:8123/dos', wait=1.5); check('se actualiza sola a la versión nueva, sin duplicarse', lambda: 'ext2.0' in wtitle() and 'ext1.0' not in wtitle())
key('ctrl+w'); go('bandyt:extensiones', wait=1); shot('ext-5')
end()
