#!/usr/bin/env python3
"""Primera vez de Bandyt instalado con el .deb: baja el motor web y muestra cómo va.
Trabaja scripts/instalar.sh, el mismo de la instalación por terminal."""
import fcntl, os, re, signal, subprocess, sys, threading
import gi
gi.require_version('Gtk', '3.0')
from gi.repository import Gdk, GdkPixbuf, GLib, Gtk, Pango

RAIZ = os.environ.get('BANDYT_PAQUETE', '/usr/lib/bandyt')
APP = os.path.join(os.environ.get('XDG_DATA_HOME') or os.path.expanduser('~/.local/share'), 'bandyt-app')
# Cada aviso del instalador, qué se muestra y hasta dónde llega la barra.
PASOS = [(r'^1/4', 'Preparando la descarga…', .04), (r'^3/4', 'Preparando el motor web…', .08), (r'Descargando Qt y', 'Descargando la base…', .5),
         (r'Descargando Qt WebEngine', 'Descargando el motor web…', .85), (r'Probando', 'Probando que todo funcione…', .96), (r'^Listo', 'Listo', 1)]
ESTILO = b"""
window { background: #11131D; } label { color: #F1F3FA; } .suave { color: #A9AEC4; } .titulo { font-size: 20px; font-weight: 600; }
progressbar trough { min-height: 8px; border-radius: 4px; background: #222638; border: none; } progressbar progress { min-height: 8px; border-radius: 4px; background: #1F7DFF; border: none; }
button { background: #222638; color: #F1F3FA; border: 1px solid #343a52; border-radius: 9px; padding: 7px 18px; box-shadow: none; text-shadow: none; } button.primario { background: #1F7DFF; border-color: #1F7DFF; }
"""


class Ventana(Gtk.Window):
    def __init__(self):
        super().__init__(title='Bandyt', resizable=False, window_position=Gtk.WindowPosition.CENTER)
        self.set_wmclass('bandyt', 'bandyt')
        self.set_default_size(460, 330)
        css = Gtk.CssProvider(); css.load_from_data(ESTILO)
        Gtk.StyleContext.add_provider_for_screen(Gdk.Screen.get_default(), css, Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION)
        caja = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=12, margin=32)
        try:
            caja.add(Gtk.Image.new_from_pixbuf(GdkPixbuf.Pixbuf.new_from_file_at_size(RAIZ + '/assets/logo/app-icon.svg', 84, 84)))
        except GLib.Error:
            pass
        self.titulo, self.texto = self.rotulo('titulo'), self.rotulo('suave')
        self.barra = Gtk.ProgressBar(margin_top=8)
        self.botones = Gtk.Box(spacing=10, halign=Gtk.Align.CENTER, margin_top=8)
        for w in (self.titulo, self.texto, self.barra, self.botones): caja.add(w)
        self.add(caja)
        self.proceso = None
        self.hasta = 0
        self.connect('destroy', lambda *_: self.salir())
        GLib.timeout_add(200, self.avanzar)
        self.empezar()

    def rotulo(self, clase):
        r = Gtk.Label(wrap=True, justify=Gtk.Justification.CENTER, max_width_chars=44, wrap_mode=Pango.WrapMode.WORD_CHAR)
        r.get_style_context().add_class(clase)
        return r

    def boton(self, texto, accion, primario=False):
        b = Gtk.Button(label=texto)
        if primario: b.get_style_context().add_class('primario')
        b.connect('clicked', lambda *_: accion())
        self.botones.add(b)

    def limpiar(self):
        for b in self.botones.get_children(): self.botones.remove(b)

    def empezar(self):
        self.limpiar()
        self.boton('Cancelar', self.salir)
        self.titulo.set_text('Preparando Bandyt')
        self.texto.set_text('Solo esta vez: descarga el motor web, unos 250 MB.')
        self.barra.show(); self.barra.set_fraction(0); self.hasta = .02
        self.botones.show_all()
        self.salida = []
        # Grupo propio: al cancelar se cortan también las descargas que haya lanzado.
        self.proceso = subprocess.Popen(['bash', RAIZ + '/scripts/instalar.sh', '--paquete'], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace', start_new_session=True)
        threading.Thread(target=self.leer, args=(self.proceso,), daemon=True).start()

    def leer(self, p):
        for linea in p.stdout:
            limpia = re.sub(r'\x1b\[[0-9;]*m', '', linea).strip()
            if limpia: GLib.idle_add(self.linea, limpia)
        GLib.idle_add(self.fin, p.wait())

    def linea(self, t):
        self.salida.append(t)
        for patron, texto, hasta in PASOS:
            if re.search(patron, t):
                self.texto.set_text(texto)
                self.barra.set_fraction(max(self.barra.get_fraction(), self.hasta)); self.hasta = hasta

    def avanzar(self):
        # Se acerca sin llegar a lo que corresponde al paso: curl no cuenta cuánto falta.
        f = self.barra.get_fraction()
        self.barra.set_fraction(f + (self.hasta - f) * .004)
        return True

    def fin(self, codigo):
        if self.proceso is None: return
        self.proceso = None
        if codigo == 0 and os.access(APP + '/motor/bin/bandyt', os.X_OK):
            os.execv(APP + '/bandyt', [APP + '/bandyt', *sys.argv[1:]])
        self.barra.hide(); self.limpiar()
        razon = next((l for l in reversed(self.salida) if l.startswith('Error')), self.salida[-1] if self.salida else '')
        red = re.search(r'^curl: |could not resolve|connection|timed out|tar: .*recoverable|download error', '\n'.join(self.salida[-8:]), re.I | re.M)
        self.titulo.set_text('No se pudo terminar')
        self.texto.set_text('Revisá tu conexión a internet y probá de nuevo.' if red else razon[:240])
        self.boton('Copiar el detalle', lambda: Gtk.Clipboard.get(Gdk.SELECTION_CLIPBOARD).set_text('\n'.join(self.salida[-40:]), -1))
        self.boton('Reintentar', self.empezar, True)
        self.botones.show_all()

    def salir(self):
        p, self.proceso = self.proceso, None
        if p:
            try: os.killpg(p.pid, signal.SIGTERM)
            except ProcessLookupError: pass
        Gtk.main_quit()


if __name__ == '__main__':
    os.makedirs(APP, exist_ok=True)
    cerrojo = open(APP + '/primera.lock', 'w')
    try:
        fcntl.flock(cerrojo, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except OSError:
        sys.exit('Bandyt ya se está preparando en otra ventana.')
    GLib.set_prgname('bandyt')
    Ventana().show_all()
    Gtk.main()
