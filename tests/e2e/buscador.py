#!/usr/bin/env python3
"""Respuesta de Quickzap sobre los resultados. Perfil nuevo con searchEngine=custom y
customSearch=http://localhost:8123/buscar?q=%s, y Ollama simulado con el modelo de Quickzap."""
from comun import *
LOG = '/tmp/ultimo-chat.json'
def ultimo(): return json.load(open(LOG))['messages'][-1]['content']
def base(q):
    c = sqlite3.connect(f'file:{DATA}/quickzap/quickzap.db?mode=ro', uri=True)
    try: return c.execute(q).fetchall()
    finally: c.close()
if os.path.exists(LOG): os.remove(LOG)
go('altura del cerro azul', wait=1); check('abre los resultados', has('Resultados')); shot('buscar-1')
check('responde sola, con los resultados de la página', lambda: 'Search: altura del cerro azul' in ultimo() and '2345 metros sobre' in ultimo() and '[3]' in ultimo(), 12); time.sleep(3); shot('buscar-2')
check('no guarda conversaciones', lambda: base('select count(*) from conversations') == [(0,)])
os.remove(LOG); go('youtube', wait=5); shot('buscar-una'); check('con una sola palabra espera al botón', lambda: not os.path.exists(LOG), 1)
go('algo imposible de saber', wait=5); shot('buscar-nada'); check('sin respuesta en los resultados se minimiza', lambda: 'imposible' in ultimo())
subprocess.run(['sqlite3', '-version'], capture_output=True)
port = subprocess.run("pgrep -af 'quickzap --port' | grep -o 'port [0-9]*' | head -1 | cut -d' ' -f2", shell=True, capture_output=True, text=True).stdout.strip()
def api(p, b): return json.load(urllib.request.urlopen(urllib.request.Request(f'http://127.0.0.1:{port}{p}', json.dumps(b).encode(), {'Content-Type': 'application/json'})))
f = api('/api/memory/corrections', {'question': 'quien es el creador de Quickzap', 'answer': 'Enzo'}); api(f'/api/memory/facts/{f["id"]}/confirm', {}); time.sleep(2)
os.remove(LOG); go('quien es el creador de quickzap', wait=5); shot('buscar-memoria'); check('la memoria corroborada responde sin usar el modelo', lambda: not os.path.exists(LOG), 1)
key('ctrl+shift+n', wait=1.5); go('altura del cerro azul', wait=4); shot('buscar-privada'); check('en privada no aparece', lambda: not os.path.exists(LOG), 1); key('ctrl+shift+w')
end()
