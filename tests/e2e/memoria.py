#!/usr/bin/env python3
"""Quickzap aprende: descarga del modelo, corrección, corroboración y uso. También la identidad ante Google.
Requiere Ollama simulado sin el modelo elegido, sitio.py con certificado (hace de accounts.google.com)
y QUICKZAP_WIKIPEDIA apuntando a sitio.py."""
from comun import *
def base(q):
    c = sqlite3.connect(f'file:{DATA}/quickzap/quickzap.db?mode=ro', uri=True)
    try: return c.execute(q).fetchall()
    finally: c.close()
def ultimo(): return json.load(open('/tmp/ultimo-chat.json'))['messages']

print('Identidad')
go('localhost:8123/agente'); check('los sitios ven Chrome', has('red:chrome js:chrome'))
go('https://accounts.google.com/agente'); check('el acceso a Google ve el motor real', has('red:real js:real'))
go('localhost:8123/a-google'); check('también tras una redirección', has('red:real js:real'))
go('localhost:8123/agente'); check('después vuelve a la normal', has('red:chrome js:chrome'))

print('Modelo')
go('localhost:8123/cerro', wait=1); key('alt+q', wait=4); shot('sin-modelo')
click(989, 476, wait=1.5); shot('descargando')
check('descarga el recomendado y lo deja elegido', lambda: base("select value from settings where key='model'")[0][0].strip('"') == 'qwen3.5:2b', 15)
time.sleep(1)

print('Búsqueda propia')
key('alt+q', wait=.5); go('bandyt:quickzap', wait=1.5); write('Donde queda el cerro Azul?'); key('Return', wait=1.2); shot('investigando')
check('busca en la web y responde con las fuentes confiables', lambda: '<<<SOURCES' in ultimo()[0]['content'] and '127.0.0.1' in ultimo()[0]['content'] and 'c.prueba' not in ultimo()[0]['content'], 15); time.sleep(2); shot('investigado')
check('la búsqueda no queda en el historial', lambda: db("select count(*) from urls where url like '%buscar%'") == [(0,)])

print('Corrección desde el chat')
write('Que altura tiene el cerro Azul?'); key('Return', wait=6)
write('no, mide 2345 metros'); key('Return', wait=2); shot('aprendiendo')
check('la detecta, la comprueba en dos sitios y la verifica', lambda: base('select answer,status from facts') == [('mide 2345 metros', 'verified')], 25); time.sleep(1); shot('aprendida')
check('guarda las citas de cada sitio', lambda: {r[0] for r in base("select site from evidence where verdict='supports'")} == {'127.0.0.1', '127.0.0.2'})
check('aprende otras formas de preguntarlo', lambda: base('select text from phrases') == [('Cuanto mide el cerro Azul?',)])
write('no, mide 9999 metros'); key('Return', wait=1)
check('una corrección falsa no se aprende', lambda: base("select question,status from facts where answer like '%9999%'") == [('Que altura tiene el cerro Azul?', 'disputed')], 25); time.sleep(1); shot('dudosa')
go('bandyt:memoria', wait=1.5); shot('memoria')
go('bandyt:quickzap', wait=1.5); write('cuanto mide el cerro azul'); key('Return', wait=3); shot('con-memoria')
check('la usa en otra conversación, con otras palabras', lambda: 'mide 2345 metros' in ultimo()[0]['content'] and '<<<SOURCES' not in ultimo()[0]['content'])
write('contame un chiste'); key('Return', wait=2.5)
check('no la mete donde no corresponde', lambda: ultimo()[-1]['content'] == 'contame un chiste' and '2345' not in ultimo()[0]['content'])
end()
