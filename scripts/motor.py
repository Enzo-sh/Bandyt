#!/usr/bin/env python3
"""Arma, prueba y actualiza el motor web de Bandyt en Linux.

  motor.py instalar    instala o repara el motor y el ejecutable
  motor.py actualizar  busca un motor más nuevo; si pasa las pruebas, lo activa
  motor.py buscar X    dice si hay una versión de Bandyt posterior a X
  motor.py programa X  descarga e instala esa versión
  motor.py volver      vuelve al motor y al programa anteriores

De dónde sale cada parte:
  - Qt WebEngine: los paquetes de Ubuntu, que incluyen H.264 y AAC. Se verifica la
    firma del repositorio y la suma de cada archivo.
  - Qt y el resto de las bibliotecas: conda-forge, en la misma versión de Qt con la
    que se compiló ese motor.
  - Bandyt: las versiones publicadas en GitHub, firmadas con una clave que no está ahí.
En sistemas con glibc anterior a 2.38 se usa el motor de conda-forge, sin H.264.
Solo usa la biblioteca estándar de Python, curl, gpgv y dpkg-deb.
"""
import hashlib, json, lzma, os, platform, re, shutil, struct, subprocess, sys, tarfile, tempfile, time

# Ruta real: se compara con la del motor en uso, y la carpeta personal puede ser un enlace.
BASE = os.path.join(os.path.realpath(os.environ.get('XDG_DATA_HOME') or os.path.expanduser('~/.local/share')), 'bandyt-app')
MOTORES = os.path.join(BASE, 'motores')
ACTUAL = os.path.join(BASE, 'motor')           # enlace al motor en uso
ESTADO = os.path.join(BASE, 'motor.json')
MAMBA = os.path.join(BASE, 'bin', 'micromamba')
LLAVES = '/usr/share/keyrings/ubuntu-archive-keyring.gpg'
ESPEJO = 'http://archive.ubuntu.com/ubuntu'    # sin TLS, pero todo se valida con la firma
SERIES = ['devel']
PAQUETES = ['libqt6webenginecore6', 'libqt6webenginecore6-bin', 'libqt6webengine6-data', 'libqt6webenginequick6',
            'qml6-module-qtwebengine', 'qml6-module-qtwebengine-controlsdelegates', 'libqt6positioning6']
RESPALDO = ['qt6-main=6.12.1', 'qt6-webengine=6.140.1']

DESCARGAS = os.environ.get('BANDYT_DESCARGAS', 'https://github.com/Enzo-sh/Bandyt/releases')
# Parte pública de la clave que firma cada versión (RSA de 3072 bits, exponente 65537).
CLAVE = int('dad4440ff88e293ad30564e5f0b122ba7a7237b891fae04a3c4a6e1c8552833d71adcaa6f29b21647a3e935165d3ed86'
            '935978f433f757ba1a6d9d62722e54635be4b715cfecb80199df0a09e65f92cf482c48b0a6960b99668e630444b878e5'
            '790f64fcc2d96bfcfdddaf0568e300320d0c46247fbeeeaba4dc858c3fb8ad7c12d05026235a3378fc760dee5440a721'
            '0bbe1d9e4cbd16d59e6818a0463610b3be4416d292c9c8139e9f1762f45289d8593fa07687e76b31803133beb5c05704'
            '3077a2a8a600ea668028bd9d3f23a51f9a22c9ca513cb5400b834ac881a755c0325270f29e1904f0aa5f619aa4f543c4'
            '1f477573e1eb776f21514827763f27071c98e3daf4fdc86cbe4be80fda6146b4f7c827e5c61ae66db1f75347dfe2b2a6'
            'a982799a7573c51e98003ab428c1cd44387ea6f733e2b2df9460f387c4d1ef27daef1db3f7682f16f4e6545c87da0145'
            '699277e5f147e75d963b44f9e1406f7e3d3ee60cf909c8c34474082653588dca5935f30688396340392298d376331307', 16)


try:
    import fcntl
except ImportError:  # en Windows solo se usan la descarga y la firma
    fcntl = None


class Falla(Exception):
    pass


def decir(texto):
    print(texto, flush=True)


def correr(*orden, **o):
    r = subprocess.run(orden, capture_output=True, text=True, **o)
    if r.returncode:
        raise Falla(f'{os.path.basename(orden[0])}: {(r.stderr or r.stdout).strip()[-600:]}')
    return r.stdout


def bajar(url, destino):
    correr('curl', '-fsSL', '--retry', '3', '--connect-timeout', '20', '-o', destino, url)


def suma_de(ruta, algoritmo):
    h = hashlib.new(algoritmo)
    with open(ruta, 'rb') as f:
        for bloque in iter(lambda: f.read(1 << 20), b''):
            h.update(bloque)
    return h.hexdigest()


# ---------- Repositorio de Ubuntu, verificado ----------
def indice(tmp):
    """Paquetes de Ubuntu, validados desde la firma hasta el índice."""
    paquetes = {}
    for serie in SERIES:
        firmado, claro = os.path.join(tmp, 'InRelease'), os.path.join(tmp, 'Release')
        bajar(f'{ESPEJO}/dists/{serie}/InRelease', firmado)
        correr('gpgv', '--keyring', LLAVES, '--output', claro, firmado)
        sumas = {}
        for m in re.finditer(r'^ ([0-9a-f]{64}|[0-9a-f]{128}) +\d+ (\S+)$', open(claro).read(), re.M):
            if len(m[1]) >= len(sumas.get(m[2], '')):
                sumas[m[2]] = m[1]
        for zona in ('main', 'universe'):
            nombre = f'{zona}/binary-amd64/Packages.xz'
            ruta = os.path.join(tmp, f'{zona}.xz')
            # Por suma y no por nombre: evita mezclar versiones si el repositorio cambia justo ahora.
            suma = sumas.get(nombre)
            if not suma:
                raise Falla('el repositorio cambió de estructura')
            tipo = 'sha512' if len(suma) == 128 else 'sha256'
            bajar(f'{ESPEJO}/dists/{serie}/{os.path.dirname(nombre)}/by-hash/{tipo.upper()}/{suma}', ruta)
            if suma_de(ruta, tipo) != suma:
                raise Falla('el índice de paquetes no coincide con la firma')
            for ficha in lzma.open(ruta, 'rt', encoding='utf-8').read().split('\n\n'):
                campos = dict(re.findall(r'^([A-Za-z0-9-]+): (.*)$', ficha, re.M))
                if 'Package' in campos:
                    paquetes[campos['Package']] = campos
    return paquetes


def disponible(paquetes):
    """(versión del motor, versión de Qt con la que se compiló)."""
    p = paquetes.get('libqt6webenginecore6')
    qt = p and re.search(r'qt6-base-private-abi \(= ([\d.]+)\)', p['Depends'])
    if not qt:
        raise Falla('Ubuntu cambió el empaquetado del motor')
    return p['Version'], qt[1]


def extraer(paquetes, nombre, tmp, destino):
    p = paquetes.get(nombre)
    if not p:
        raise Falla(f'falta el paquete {nombre}')
    deb = os.path.join(tmp, nombre + '.deb')
    bajar(f'{ESPEJO}/{p["Filename"]}', deb)
    tipo = 'sha512' if 'SHA512' in p else 'sha256'
    if suma_de(deb, tipo) != p.get(tipo.upper()):
        raise Falla(f'{nombre} no coincide con su suma de verificación')
    correr('dpkg-deb', '-x', deb, destino)


# ---------- Compatibilidad con glibc anteriores ----------
def glibc():
    return tuple(int(n) for n in platform.libc_ver()[1].split('.')[:2] if n.isdigit())


def bajar_exigencia(ruta, maxima):
    """El motor pide las versiones 2.43 y 2.44 de unas pocas funciones de libm (sinh,
    acosf...). Existen desde siempre en GLIBC_2.2.5 con el mismo resultado: solo cambió
    cómo informan errores. Se reescribe la referencia de versión de esas funciones; si
    apareciera cualquier otra, se rechaza el motor."""
    inocuas = {'sinh', 'cosh', 'tanh', 'asinh', 'acosh', 'atanh', 'acos', 'asin', 'atan2', 'log10', 'log2', 'log', 'exp', 'exp2',
               'pow', 'hypot', 'sqrt', 'fmod', 'remainder', 'lgamma', 'tgamma', 'j0', 'j1', 'y0', 'y1'}
    inocuas |= {n + 'f' for n in inocuas}
    d = bytearray(open(ruta, 'rb').read())
    if d[:6] != b'\x7fELF\x02\x01':
        raise Falla(f'{ruta} no es un ELF de 64 bits')
    shoff, = struct.unpack_from('<Q', d, 0x28)
    shentsize, shnum, _ = struct.unpack_from('<HHH', d, 0x3A)
    S = [struct.unpack_from('<IIQQQQIIQQ', d, shoff + i * shentsize) for i in range(shnum)]
    texto = lambda off: d[off:d.index(b'\0', off)].decode()
    dyn = next(s for s in S if s[1] == 11)
    cadenas = S[dyn[6]][4]
    versiones = next((s for s in S if s[1] == 0x6fffffff), None)
    necesarias = next((s for s in S if s[1] == 0x6ffffffe), None)
    if not necesarias:
        return 0
    # Versión base que se va a usar en su lugar; su texto ya está en la tabla.
    base = 'GLIBC_2.2.5'
    donde = d.find(b'\0' + base.encode() + b'\0', cadenas)
    hash_base = 0
    for c in base.encode():
        hash_base = (hash_base << 4) + c
        alto = hash_base & 0xf0000000
        hash_base = (hash_base ^ (alto >> 24)) & ~alto & 0xffffffff
    cambiar, off = {}, necesarias[4]
    while True:
        _, cuantas, archivo, aux, sig = struct.unpack_from('<HHIII', d, off)
        a = off + aux
        for _ in range(cuantas):
            _, _, otro, nombre, prox = struct.unpack_from('<IHHII', d, a)
            v = texto(cadenas + nombre)
            m = re.fullmatch(r'GLIBC_(\d+)\.(\d+)(?:\.\d+)?', v)
            if m and (int(m[1]), int(m[2])) > maxima:
                cambiar[otro & 0x7fff] = (a, v, texto(cadenas + archivo))
            a += prox
        if not sig:
            break
        off += sig
    if not cambiar:
        return 0
    if donde < 0:
        raise Falla('no hay versión base de glibc para usar')
    for i in range(dyn[5] // dyn[9]):
        v, = struct.unpack_from('<H', d, versiones[4] + 2 * i)
        if (v & 0x7fff) in cambiar:
            nombre = texto(cadenas + struct.unpack_from('<I', d, dyn[4] + i * dyn[9])[0])
            if nombre not in inocuas or not cambiar[v & 0x7fff][2].startswith('libm.so'):
                raise Falla(f'el motor necesita {nombre} de {cambiar[v & 0x7fff][1]}, que este sistema no tiene')
    for a, _, _ in cambiar.values():
        struct.pack_into('<I', d, a, hash_base)
        struct.pack_into('<I', d, a + 8, donde + 1 - cadenas)
    with open(ruta, 'wb') as f:
        f.write(d)
    return len(cambiar)


# ---------- Armado ----------
def entorno(destino, *paquetes):
    decir('   Descargando Qt y sus bibliotecas')
    correr(MAMBA, 'create', '-y', '-q', '-p', destino, '-c', 'conda-forge', '--override-channels', *paquetes,
           env={**os.environ, 'MAMBA_ROOT_PREFIX': os.path.join(BASE, 'cache')})


def faltantes(ruta, lib):
    sal = subprocess.run(['ldd', '-r', ruta], capture_output=True, text=True, env={**os.environ, 'LD_LIBRARY_PATH': lib})
    t = sal.stdout + sal.stderr
    return (sorted(set(re.findall(r'(\S+) => not found', t))), sorted(set(re.findall(r'undefined symbol: (\S+?)[,\s]', t))),
            sorted(set(re.findall(r"version `(\S+)' not found", t))))


def de_soname(paquetes, soname):
    """Paquete de Ubuntu que trae una biblioteca: libicuuc.so.79 -> libicu79."""
    base, num = re.fullmatch(r'(.+)\.so\.([\d.]+)', soname).groups()
    pelado = base + ('-' if base[-1].isdigit() else '') + num
    if base.startswith('libicu'):
        pelado = 'libicu' + num
    for n in (pelado, pelado + 't64', pelado.lower(), pelado.lower() + 't64'):
        if n in paquetes:
            return n
    # Una familia en un solo paquete: libabsl_hash.so.20260526 -> libabsl20260526.
    familia = re.match(r'lib[a-z]+', base)[0]
    for n in (familia + num, familia + num + 't64'):
        if n in paquetes:
            return n
    raise Falla(f'no se encontró de dónde sacar {soname}')


def armar_ubuntu(destino, tmp, paquetes):
    version, qt = disponible(paquetes)
    entorno(destino, f'qt6-main={qt}', 'nss', 'alsa-lib', 'libxkbfile', 'patchelf')
    raiz = os.path.join(tmp, 'raiz')
    decir(f'   Descargando Qt WebEngine {version.split("+")[0]} con H.264 y AAC')
    for n in PAQUETES:
        extraer(paquetes, n, tmp, raiz)
    origen, lib = os.path.join(raiz, 'usr/lib/x86_64-linux-gnu'), os.path.join(destino, 'lib')
    nucleo = os.path.join(lib, 'libQt6WebEngineCore.so.6')

    def traer():
        for f in os.listdir(origen):
            if '.so.' in f and not os.path.lexists(os.path.join(lib, f)):
                shutil.copy2(os.path.join(origen, f), os.path.join(lib, f), follow_symlinks=False)
                if not os.path.islink(os.path.join(lib, f)):
                    bajar_exigencia(os.path.join(lib, f), glibc())
    traer()
    # Lo que no esté ni en conda-forge ni en el sistema se toma de Ubuntu.
    for _ in range(6):
        libs, simbolos, versiones = faltantes(nucleo, lib)
        if not libs:
            break
        for n in sorted({de_soname(paquetes, s) for s in libs}):
            extraer(paquetes, n, tmp, raiz)
        traer()
    if libs or simbolos or versiones:
        raise Falla(f'el motor no es compatible con este sistema: {(libs + simbolos + versiones)[:5]}')

    dato = lambda *p: os.path.join(destino, *p)
    shutil.copytree(os.path.join(origen, 'qt6/qml/QtWebEngine'), dato('lib/qt6/qml/QtWebEngine'), dirs_exist_ok=True)
    shutil.copytree(os.path.join(raiz, 'usr/share/qt6'), dato('share/qt6'), dirs_exist_ok=True)
    proceso = dato('lib/qt6/QtWebEngineProcess')
    shutil.copy2(os.path.join(raiz, 'usr/lib/qt6/libexec/QtWebEngineProcess'), proceso)
    bajar_exigencia(proceso, glibc())
    correr(dato('bin/patchelf'), '--force-rpath', '--set-rpath', '$ORIGIN/..', proceso)
    return {'version': version, 'qt': qt, 'origen': 'ubuntu', 'h264': True}


def armar_respaldo(destino):
    entorno(destino, *RESPALDO)
    return {'version': RESPALDO[1].split('=')[1], 'qt': RESPALDO[0].split('=')[1], 'origen': 'conda-forge', 'h264': False}


def probar(destino):
    """Abre una página real, sin ventana, con el motor nuevo. True si todo respondió."""
    datos = tempfile.mkdtemp(prefix='bandyt-prueba-')
    try:
        guion = f'. "{BASE}/entorno.sh"; usar_sistema; exec "{destino}/bin/bandyt" --autoprueba --data-dir "{datos}"'
        r = subprocess.run(['bash', '-c', guion], capture_output=True, text=True, timeout=90,
                           env={**os.environ, 'QT_QPA_PLATFORM': 'offscreen'})
        return r.returncode == 0, (r.stdout.strip() + '\n' + r.stderr.strip())[-800:]
    except subprocess.TimeoutExpired:
        return False, 'la prueba no terminó a tiempo'
    finally:
        shutil.rmtree(datos, ignore_errors=True)


def leer():
    try:
        return json.load(open(ESTADO))
    except (OSError, ValueError):
        return {}


def guardar(estado):
    with open(ESTADO + '.nuevo', 'w') as f:
        json.dump(estado, f, indent=1)
    os.replace(ESTADO + '.nuevo', ESTADO)


def activar(destino, ficha, fallido=None):
    estado = leer()
    with open(os.path.join(destino, 'ficha.json'), 'w') as f:
        json.dump(ficha, f)
    anterior = os.path.realpath(ACTUAL) if os.path.exists(ACTUAL) else None
    if os.path.isdir(ACTUAL) and not os.path.islink(ACTUAL):  # instalaciones 1.0
        anterior = os.path.join(MOTORES, 'version-1.0')
        os.rename(ACTUAL, anterior)
    enlace = ACTUAL + '.nuevo'
    if os.path.lexists(enlace):
        os.unlink(enlace)
    os.symlink(os.path.relpath(destino, BASE), enlace)
    os.replace(enlace, ACTUAL)  # el cambio es atómico
    if anterior == destino:
        anterior = estado.get('anterior')
    guardar({**ficha, 'anterior': anterior, 'revisado': int(time.time()), 'fallido': fallido})
    # Se conserva solo el anterior.
    for n in os.listdir(MOTORES):
        ruta = os.path.join(MOTORES, n)
        if ruta not in (destino, anterior):
            shutil.rmtree(ruta, ignore_errors=True)


def construir(ejecutable, paquetes, tmp):
    if paquetes:
        version, qt = disponible(paquetes)
        nombre = f'{version}-qt{qt}'
    else:
        nombre = 'respaldo-' + RESPALDO[1].split('=')[1]
    destino = os.path.join(MOTORES, re.sub(r'[^\w.-]', '_', nombre))
    if os.path.realpath(ACTUAL) == destino:
        destino += '-b'
    shutil.rmtree(destino, ignore_errors=True)
    try:
        ficha = armar_ubuntu(destino, tmp, paquetes) if paquetes else armar_respaldo(destino)
        shutil.copy2(ejecutable, os.path.join(destino, 'bin/bandyt'))
        decir('   Probando el motor')
        bien, detalle = probar(destino)
        if not bien:
            raise Falla('el motor no pasó la prueba: ' + detalle)
        return destino, ficha
    except BaseException:
        shutil.rmtree(destino, ignore_errors=True)
        raise


def puede_ubuntu():
    if glibc() < (2, 38):
        return 'tu sistema tiene una glibc anterior a la 2.38'
    for f in ('gpgv', 'dpkg-deb'):
        if not shutil.which(f):
            return f'falta {f}'
    return None if os.path.exists(LLAVES) else 'falta el paquete ubuntu-keyring'


# ---------- Bandyt ----------
def rutas_relativas(destino):
    """Qt guarda en qt6.conf la carpeta donde se armó. En una copia tiene que apuntar a sí
    misma: la original se borra en la actualización siguiente."""
    conf = os.path.join(destino, 'bin/qt6.conf')
    texto = open(conf).read()
    m = re.search(r'^Prefix *= *(.+)$', texto, re.M)
    if not m:
        raise Falla('la configuración de Qt no es la esperada')
    if m[1].startswith('/'):
        texto = texto.replace(m[1] + '/', '').replace(m[0], 'Prefix = ..')
    if re.search(r'= */', texto):
        raise Falla('la configuración de Qt tiene rutas fijas')
    os.unlink(conf)  # no se escribe sobre el archivo compartido
    with open(conf, 'w') as f:
        f.write(texto)


def firma_valida(datos, firma):
    """RSA PKCS#1 v1.5 con SHA-256, comparando el bloque completo."""
    largo = (CLAVE.bit_length() + 7) // 8
    if len(firma) != largo:
        return False
    prefijo = bytes.fromhex('3031300d060960864801650304020105000420')
    resumen = prefijo + hashlib.sha256(datos).digest()
    esperado = b'\0\1' + b'\xff' * (largo - len(resumen) - 3) + b'\0' + resumen
    return pow(int.from_bytes(firma, 'big'), 65537, CLAVE).to_bytes(largo, 'big') == esperado


def numero(version):
    if not re.fullmatch(r'\d{1,4}(\.\d{1,4}){1,3}', version):
        raise Falla('número de versión no válido')
    return tuple(int(n) for n in version.split('.'))


def publicada(tmp):
    """Datos de la última versión publicada, con la firma comprobada."""
    ficha, firma = os.path.join(tmp, 'version.json'), os.path.join(tmp, 'version.json.sig')
    bajar(f'{DESCARGAS}/latest/download/version.json', ficha)
    bajar(f'{DESCARGAS}/latest/download/version.json.sig', firma)
    datos = open(ficha, 'rb').read()
    if not firma_valida(datos, open(firma, 'rb').read()):
        raise Falla('la versión publicada no tiene una firma válida')
    todo = json.loads(datos)
    if not re.fullmatch(r'v[\w.-]{1,40}', todo['etiqueta']) or not re.fullmatch(r'[\w.-]{1,80}', todo['linux']['archivo']):
        raise Falla('la ficha de la versión no es válida')
    return todo


def limpiar_acceso():
    """Las versiones hasta la 1.5 escribían un lema en el acceso del menú de aplicaciones."""
    ruta = os.path.expanduser('~/.local/share/applications/bandyt.desktop')
    try:
        with open(ruta, encoding='utf-8') as f:
            texto = f.read()
        nuevo = texto.replace('Comment=Navega más, con menos', 'Comment=Navegador web')
        if nuevo != texto:
            with open(ruta, 'w', encoding='utf-8') as f:
                f.write(nuevo)
    except OSError:
        pass


def buscar(actual):
    limpiar_acceso()
    with tempfile.TemporaryDirectory(prefix='bandyt-') as tmp:
        linux = publicada(tmp)['linux']
        decir('nueva ' + linux['version'] if numero(linux['version']) > numero(actual) else 'sin-cambios')


def programa(actual):
    with tempfile.TemporaryDirectory(prefix='bandyt-') as tmp:
        todo = publicada(tmp)
        linux = todo['linux']
        if numero(linux['version']) <= numero(actual):
            decir('sin-cambios')
            return
        paquete = os.path.join(tmp, 'bandyt.tar.gz')
        bajar(f'{DESCARGAS}/download/{todo["etiqueta"]}/{linux["archivo"]}', paquete)
        if suma_de(paquete, 'sha256') != linux['sha256']:
            raise Falla('la descarga no coincide con la versión publicada')
        with tarfile.open(paquete) as t:
            for m in t.getmembers():
                if m.name.split('/')[0] != 'Bandyt' or '..' in m.name.split('/') or not (m.isfile() or m.isdir()):
                    raise Falla('el paquete tiene archivos inesperados')
            t.extractall(tmp)
        nuevo = os.path.join(tmp, 'Bandyt')
        usado = os.path.realpath(ACTUAL)
        destino = os.path.join(MOTORES, re.sub(r'-p[\d.]+$', '', os.path.basename(usado)) + '-p' + linux['version'])
        if destino == usado:  # ya está activa: un segundo pedido no puede borrar el motor en uso
            decir('instalada ' + linux['version'])
            return
        shutil.rmtree(destino, ignore_errors=True)
        try:
            # Copia por enlaces: no ocupa lugar y Bandyt puede seguir abierto con la anterior.
            shutil.copytree(usado, destino, symlinks=True, copy_function=os.link)
            for f in ('bin/bandyt', 'ficha.json'):
                if os.path.lexists(os.path.join(destino, f)):
                    os.unlink(os.path.join(destino, f))  # se reemplaza, no se escribe sobre el compartido
            shutil.copyfile(os.path.join(nuevo, 'bin/bandyt'), os.path.join(destino, 'bin/bandyt'))
            os.chmod(os.path.join(destino, 'bin/bandyt'), 0o755)
            rutas_relativas(destino)
            bien, detalle = probar(destino)
            if not bien:
                raise Falla('la versión nueva no pasó la prueba: ' + detalle)
            ia = os.path.join(BASE, 'quickzap')
            shutil.rmtree(ia + '.nuevo', ignore_errors=True)
            shutil.copytree(os.path.join(nuevo, 'extras/quickzap'), ia + '.nuevo')
        except BaseException:
            shutil.rmtree(destino, ignore_errors=True)
            raise
        estado = leer()
        activar(destino, {c: estado[c] for c in ('version', 'qt', 'origen', 'h264') if c in estado}, fallido=estado.get('fallido'))
        shutil.rmtree(ia + '.viejo', ignore_errors=True)
        if os.path.exists(ia):
            os.rename(ia, ia + '.viejo')
        os.rename(ia + '.nuevo', ia)
        shutil.rmtree(ia + '.viejo', ignore_errors=True)
        for f in ('entorno.sh', 'motor.py'):
            shutil.copyfile(os.path.join(nuevo, 'scripts', f), os.path.join(BASE, f + '.nuevo'))
            os.replace(os.path.join(BASE, f + '.nuevo'), os.path.join(BASE, f))
        decir('instalada ' + linux['version'])


def instalar(ejecutable):
    motivo = puede_ubuntu()
    with tempfile.TemporaryDirectory(prefix='bandyt-') as tmp:
        if not motivo:
            try:
                activar(*construir(ejecutable, indice(tmp), tmp))
                return
            except Falla as e:
                motivo = str(e)
        decir(f'   Aviso: se instala el motor sin H.264, porque {motivo}')
        activar(*construir(ejecutable, None, tmp))


def actualizar():
    estado = leer()
    if estado.get('origen') != 'ubuntu':
        decir('sin-cambios')
        return
    with tempfile.TemporaryDirectory(prefix='bandyt-') as tmp:
        paquetes = indice(tmp)
        version, _ = disponible(paquetes)
        nueva = subprocess.run(['dpkg', '--compare-versions', version, 'gt', estado['version']]).returncode == 0
        if not nueva or version == estado.get('fallido'):
            guardar({**estado, 'revisado': int(time.time())})
            decir('sin-cambios')
            return
        try:
            activar(*construir(os.path.join(ACTUAL, 'bin/bandyt'), paquetes, tmp))
        except Falla:
            guardar({**estado, 'revisado': int(time.time()), 'fallido': version})
            raise
        decir('actualizado ' + version)


def volver():
    estado = leer()
    anterior = estado.get('anterior')
    if not anterior or not os.path.isdir(anterior):
        raise Falla('no hay un motor anterior guardado')
    try:
        ficha = json.load(open(os.path.join(anterior, 'ficha.json')))
    except (OSError, ValueError):
        ficha = {'version': '0', 'origen': 'conda-forge', 'h264': False}
    # La versión que se abandona no se vuelve a instalar sola.
    activar(anterior, ficha, fallido=estado.get('version'))
    decir('actualizado')


if __name__ == '__main__':
    os.makedirs(MOTORES, exist_ok=True)
    with open(os.path.join(BASE, 'motor.lock'), 'w') as cerrojo:
        try:
            fcntl.flock(cerrojo, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except OSError:
            sys.exit('ya hay una instalación o actualización en curso')
        try:
            accion = sys.argv[1] if len(sys.argv) > 1 else ''
            if accion == 'instalar': instalar(sys.argv[2])
            elif accion == 'actualizar': actualizar()
            elif accion == 'buscar': buscar(sys.argv[2])
            elif accion == 'programa': programa(sys.argv[2])
            elif accion == 'volver': volver()
            else: sys.exit(__doc__)
        except Falla as e:
            sys.exit(f'Error: {e}')
        except (OSError, ValueError, KeyError, TypeError, tarfile.TarError) as e:
            sys.exit(f'Error inesperado: {e}')
