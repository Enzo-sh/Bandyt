#!/usr/bin/env python3
"""El actualizador de Linux, con una instalación y una descarga de mentira.

Pedir dos veces la misma actualización no puede romper la instalación en uso.
Uso: python3 tests/scripts/prueba_actualizador.py
"""
import hashlib, importlib.util, io, json, os, tarfile, tempfile, unittest

MOTOR = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../scripts/motor.py')


class Actualizador(unittest.TestCase):
    def preparar(self, tmp, por_enlace=False):
        datos = os.path.join(tmp, 'datos')
        os.makedirs(datos)
        if por_enlace:
            os.symlink(datos, os.path.join(tmp, 'enlace'))
            datos = os.path.join(tmp, 'enlace')
        os.environ['XDG_DATA_HOME'] = datos
        ficha = importlib.util.spec_from_file_location('motor', MOTOR)
        m = importlib.util.module_from_spec(ficha)
        ficha.loader.exec_module(m)
        viejo = os.path.join(m.MOTORES, 'motor-p1.0.0')
        os.makedirs(viejo + '/bin')
        open(viejo + '/bin/bandyt', 'w').write('1.0.0')
        open(viejo + '/bin/qt6.conf', 'w').write('[Paths]\nPrefix = ..\n')
        open(viejo + '/ficha.json', 'w').write('{}')
        os.symlink('motores/motor-p1.0.0', m.ACTUAL)
        m.guardar({'version': '6', 'origen': 'ubuntu'})
        os.makedirs(m.BASE + '/quickzap')
        m.probar = lambda destino: (True, '')
        m.decir = lambda texto: self.dicho.append(texto)
        self.dicho = []
        self.publicar(m, '1.1.0')
        return m

    def publicar(self, m, version):
        paquete = io.BytesIO()
        with tarfile.open(fileobj=paquete, mode='w:gz') as t:
            for nombre in ('bin/bandyt', 'extras/quickzap/a.py', 'scripts/motor.py', 'scripts/entorno.sh'):
                f = tarfile.TarInfo('Bandyt/' + nombre)
                f.size = len(version)
                t.addfile(f, io.BytesIO(version.encode()))
        m.publicada = lambda tmp: {'etiqueta': 'v' + version, 'linux': {'version': version, 'archivo': 'x', 'sha256': hashlib.sha256(paquete.getvalue()).hexdigest()}}
        m.bajar = lambda url, destino: open(destino, 'wb').write(paquete.getvalue())

    def en_uso(self, m):
        with open(os.path.join(m.ACTUAL, 'bin/bandyt')) as f:
            return f.read()

    def dos_veces(self, por_enlace):
        with tempfile.TemporaryDirectory() as tmp:
            m = self.preparar(tmp, por_enlace)
            m.programa('1.0.0')
            m.programa('1.0.0')  # el Bandyt abierto sigue siendo el anterior y vuelve a pedirla
            self.assertEqual(self.en_uso(m), '1.1.0')
            self.assertEqual(self.dicho, ['instalada 1.1.0'] * 2)
            self.assertTrue(os.path.isfile(os.path.join(m.leer()['anterior'], 'bin/bandyt')), 'se perdió la versión anterior')
            m.volver()
            self.assertEqual(self.en_uso(m), '1.0.0')

    def test_dos_veces(self):
        self.dos_veces(False)

    def test_dos_veces_con_la_carpeta_personal_enlazada(self):
        self.dos_veces(True)


if __name__ == '__main__':
    unittest.main()
