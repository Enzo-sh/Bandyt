#!/usr/bin/env python3
"""Actualiza Bandyt en Windows. Lo corre el Python que trae el instalador.

  windows.py buscar X       dice si hay una versión posterior a X
  windows.py programa X     la descarga y comprueba la firma y la suma
  windows.py reemplazar P   espera a que cierre el proceso P, instala lo descargado y vuelve a abrir
"""
import ctypes, json, os, subprocess, sys, tempfile, time

from motor import DESCARGAS, Falla, bajar, decir, numero, publicada, suma_de

DATOS = os.path.join(os.environ['LOCALAPPDATA'], 'bandyt')
LISTO = os.path.join(DATOS, 'actualizacion')


def anotar():
    os.makedirs(DATOS, exist_ok=True)
    with open(os.path.join(DATOS, 'actualizacion.json'), 'w') as f:
        json.dump({'revisado': int(time.time())}, f)


def nueva(actual, tmp):
    todo = publicada(tmp)
    w = todo.get('windows')
    return (todo['etiqueta'], w) if w and numero(w['version']) > numero(actual) else (None, None)


def programa(actual):
    with tempfile.TemporaryDirectory(prefix='bandyt-') as tmp:
        etiqueta, w = nueva(actual, tmp)
        if not w:
            return decir('sin-cambios')
        os.makedirs(LISTO, exist_ok=True)
        destino = os.path.join(LISTO, 'instalador.exe')
        bajar(f'{DESCARGAS}/download/{etiqueta}/{w["archivo"]}', destino + '.parte')
        if suma_de(destino + '.parte', 'sha256') != w['sha256']:
            os.unlink(destino + '.parte')
            raise Falla('la descarga no coincide con la versión publicada')
        os.replace(destino + '.parte', destino)
        with open(os.path.join(LISTO, 'suma'), 'w') as f:
            f.write(w['sha256'])
        decir('instalada ' + w['version'])


def reemplazar(pid):
    SINCRONIZAR = 0x100000
    k = ctypes.windll.kernel32
    k.OpenProcess.restype = ctypes.c_void_p
    p = k.OpenProcess(SINCRONIZAR, False, pid)
    if p:
        k.WaitForSingleObject(ctypes.c_void_p(p), 30000)
    destino = os.path.join(LISTO, 'instalador.exe')
    if suma_de(destino, 'sha256') != open(os.path.join(LISTO, 'suma')).read().strip():
        raise Falla('el instalador cambió desde que se comprobó')
    # Este Python está en la carpeta que se va a reemplazar: no espera al instalador.
    subprocess.Popen([destino, '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', '/ABRIR=1'], close_fds=True, cwd=LISTO,
                     creationflags=subprocess.DETACHED_PROCESS | subprocess.CREATE_NEW_PROCESS_GROUP)


if __name__ == '__main__':
    for salida in (sys.stdout, sys.stderr):
        if salida:
            salida.reconfigure(encoding='utf-8')
    try:
        accion, dato = sys.argv[1], sys.argv[2]
        if accion == 'buscar':
            with tempfile.TemporaryDirectory(prefix='bandyt-') as tmp:
                w = nueva(dato, tmp)[1]
            anotar()
            decir('nueva ' + w['version'] if w else 'sin-cambios')
        elif accion == 'programa': programa(dato)
        elif accion == 'reemplazar': reemplazar(int(dato))
        else: sys.exit(__doc__)
    except Falla as e:
        sys.exit(f'Error: {e}')
    except (OSError, ValueError, KeyError, TypeError, IndexError) as e:
        sys.exit(f'Error inesperado: {e}')
