**Novedades**
- Abre antes: no carga pestañas que no se ven, y adelanta la página del enlace o de la pestaña donde apoyás el puntero.
- Bandyt como predeterminado para enlaces, HTML, PDF, imágenes, audio y video web, y correo (Ajustes, Acerca de Bandyt).
- Android: abre archivos HTML e imágenes, «Buscar en Bandyt» al seleccionar texto, y figura en más aplicaciones.

**Correcciones en Linux**
- Actualizar dos veces seguidas ya no rompe la instalación.
- Un enlace tocado en otro programa se abre en el Bandyt que ya está abierto, no en uno nuevo.

**Si Bandyt ya no te abre**, pegá esto en una terminal. Tus marcadores e historial no se tocaron:

```bash
python3 ~/.local/share/bandyt-app/motor.py volver && python3 ~/.local/share/bandyt-app/motor.py programa 1.8.0
```
