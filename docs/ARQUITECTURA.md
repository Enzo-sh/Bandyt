# Arquitectura

## Elección del motor

| Opción | Compatibilidad | Consumo | Linux y Windows | Resultado |
|---|---|---|---|---|
| Electron | Alta | Suma Node y una interfaz web con su propio proceso | Sí | Descartado |
| CEF | Alta | Bajo | Sí | Válido; obliga a escribir toda la interfaz e integración aparte |
| WebKitGTK / WebView2 | Distinta en cada sistema | Bajo | Un motor diferente por sistema | Descartado |
| GeckoView / Servo | No hay versión de escritorio integrable y estable | – | – | Descartado |
| **Qt WebEngine** | Alta (Chromium) | Sin proceso para la interfaz | Sí, mismo motor | **Elegido** |

La interfaz es QML nativo y se dibuja en la misma escena que la página. No usa HTML ni Node. Hay tres piezas aparte: Quickzap, que es un programa en Python y solo corre al usarla; el traductor, que vive en una página sin ventana; y la página que se abre al escanear el código QR.

## Capas

```
ui/            Interfaz (QML)
  engine/      Única parte de la interfaz que toca QtWebEngine
src/app/       Arranque, instancia única, iconos
src/engine/    Perfiles, permisos, descargas, extensiones, anuncios, traducción y sitios peligrosos
src/assistant/ Quickzap: encendido, conversación, correcciones y descarga del modelo
src/platform/  Programa predeterminado, segundo plano, voz, fondo translúcido, memoria y CPU, placa de video, llavero, actualizador
src/sync/      Vínculo y sincronización con el teléfono, código QR
src/core/      Pestañas y grupos, importación, sesión, historial, marcadores, contraseñas, ajustes, direcciones
scripts/       Instalación en Linux, armado del motor y actualizador de Windows
instaladores/  Paquete .deb e instalador de Windows
```

`core` no depende del motor ni de la interfaz, y por eso se prueba sin abrir una ventana. `TabModel` es la única fuente de verdad: el motor escribe en él y la interfaz lo lee. `ui/chrome/PageMenu.qml` también importa QtWebEngine, solo por los nombres de las acciones del menú contextual.

## Decisiones

- **El perfil nace con su carpeta.** Cambiarla después hace caer al motor al activar una extensión; es un error conocido de Qt 6.10 y 6.11.
- **Páginas internas nativas.** Inicio, historial, ajustes y las demás (`bandyt:`) son QML: no abren un proceso.
- **El motor se crea tarde.** Una pestaña restaurada guarda solo título y dirección hasta que se la mira.
- **Una base SQLite** para historial, marcadores, descargas y permisos; un INI para ajustes; un JSON atómico para la sesión, que se guarda como mucho 1,5 s después de cada cambio.
- **Una sola instancia por perfil.** Abrir un enlace desde otro programa se lo pasa a la ventana existente, por un canal en `XDG_RUNTIME_DIR`.
- **Ventanas privadas** con un perfil en memoria que se destruye al cerrar la última. No heredan permisos guardados.
- **Permisos.** Se pregunta siempre, y las decisiones se ven y se cambian en Ajustes. Por defecto nada queda concedido.
- **Extensiones.** El motor las instala siempre en una carpeta nueva y las carga apagadas en cada inicio. Bandyt les pone la clave del autor, que fija su identificador, las actualiza en su misma carpeta y recuerda cuáles apagaste.
- **Anuncios.** `AdFilter` compila las listas a tablas ordenadas, fuera del hilo de la interfaz, y no cambia más. `RequestFilter` lo consulta en cada pedido. `assets/scripts/pagina.js` manda las clases e ids que usa la página y recibe solo los que hay que ocultar: los 13.000 selectores genéricos nunca llegan al sitio.
- **Traducción.** `assets/scripts/traducir.js` parte la página en frases y las pide cuando están cerca de verse. `Translator` las traduce en una página sin ventana, con su propio perfil en memoria y un esquema (`bandyt-traductor:`) que ningún sitio puede abrir. Cada modelo se compara con la huella que publica Mozilla.
- **Grupos y vista dividida.** Viven en `TabModel`: las pestañas de un grupo están siempre juntas y cada una sabe cuál es su pareja. La barra de arriba y la del costado dibujan lo mismo.
- **Importar.** `Importer` lee una copia de la base del otro navegador, nunca la original. No descifra sus contraseñas, aunque en Linux se podría: es lo que hace un programa que las roba. Se usa la exportación oficial.
- **Sincronización.** La PC atiende al teléfono en la red local; no hay nada en el medio. Gana el último cambio de cada marcador, y los borrados se recuerdan para que no vuelvan. Las horas se corrigen con la diferencia entre los dos relojes. Si no hay teléfonos vinculados, no se abre ningún puerto. Protocolo en `src/sync/Sync.h`.
- **Modo lectura.** `lectura.js` muestra el artículo encima de la página, que queda intacta debajo. Es el mismo archivo en Android.
- **Segundo plano.** `Background` solo mira el sistema cuando Bandyt no está adelante. Tiene tres niveles: en uso, detrás y ceder. Cede si otros programas usan un núcleo o más, si hay procesos esperando turno, si queda poca memoria o si GameMode está activo. La página visible se reemplaza por una foto y el motor la congela; mover el puntero encima o volver a la ventana la reanuda. En Linux, Bandyt pide a systemd un grupo propio, porque bajar la prioridad con `nice` no se puede deshacer sin permisos de administrador.
  Una página congelada tampoco notifica: por eso existe «No suspender este sitio».
- **Texto del historial.** Tabla FTS5 `page_text`, atada a `urls` por un disparador: al borrar la dirección se va su texto. Lo junta `WebSurface.qml` cuando la página estuvo 4 segundos a la vista. Quickzap lo usa para leer pestañas suspendidas sin despertarlas.
- **Varias pestañas.** `pages.py` elige de cada una los párrafos que mejor responden a la pregunta; si se compara, pesan más los que tienen precios y medidas. Lo hace sin llamar al modelo, así que no agrega espera.
- **Quickzap en el teléfono.** `Sync` recibe la pregunta y `Assistant::relay` la pasa a Quickzap. Cada parte de la respuesta va cifrada y numerada.
- **Placa de video.** Con una dedicada se dibuja en la placa y se usa más memoria de video. Si Bandyt se cae en los primeros 15 segundos, la vez siguiente abre en modo compatible.
- **Sandbox obligatorio.** Bandyt nunca lo desactiva. Si el sistema lo impide, el instalador explica cómo autorizarlo.
- **Identificación.** Se quita `QtWebEngine` del agente de usuario, porque muchos sitios rechazan navegadores que no reconocen. La excepción son `accounts.google.com` y `accounts.youtube.com`: comparan esa identificación con otras señales y rechazan a quien dice ser Chrome sin serlo, así que ahí va la real, por red y en JavaScript. Tras una redirección el motor no deja cambiarla, y por eso Bandyt vuelve a entrar directo.
- **Barra translúcida sin transparencia.** Se pinta con el fondo de pantalla del usuario (COSMIC, GNOME, KDE o Windows), reducido a 96×54 y difuminado una vez. Así no se ven otras ventanas y no hay desenfoque en vivo que gaste placa. La claridad se acota para que el texto se lea con cualquier fondo.
- **Respuesta al buscar.** `SearchAnswer.qml` lee títulos y textos de la página de resultados ya cargada, sin pedir nada más a la red, y Quickzap (`search.py`) obliga al modelo a contestar solo con eso y a citar. No hay modelos reentrenados: sirve con cualquiera y no inventa menos por saber más, sino por tener la fuente delante. La lectura es genérica (títulos con enlace); si un buscador cambia mucho su página, puede quedarse sin resultados.
- **Investigación.** Quickzap decide cuándo hace falta buscar y se lo pide a Bandyt, que abre el buscador del usuario en una vista oculta (`Researcher.qml`), lee los resultados y la destruye. Quickzap abre solo los sitios de su lista, por HTTPS, y descarta redirecciones a otros.
- **Memoria de Quickzap.** Vive en Quickzap (`memory.py`, `verify.py`), no en Bandyt. El modelo no decide solo: su veredicto vale únicamente si cita una frase que está en la fuente y que contiene las cifras de la corrección. Detalle en `extras/quickzap/docs/MEMORY.md`.
- **Anuncios sin observador.** `pagina.js` no usa `MutationObserver`: con él, el motor anota cada elemento que se agrega. Compara el tamaño de la página cada tanto, y al desplazarse o hacer clic.
- **El `.deb` no trae el motor.** Lo baja cada usuario la primera vez (`primera_vez.py`), y desde ahí Bandyt se actualiza sin contraseña de administrador. El paquete agrega el menú y el permiso de AppArmor.
- **Windows.** El instalador trae todo: Qt con su motor, las bibliotecas del compilador y un Python propio, aislado, para Quickzap y el actualizador (`scripts/windows.py`). Se compila, se instala y se prueba en cada cambio con `.github/workflows/windows.yml`. La clave de las contraseñas la protege Windows (DPAPI).
- **Programa predeterminado.** En Linux, `DefaultApps` escribe `mimeapps.list` y, si existe, la lista propia del escritorio (`cosmic-mimeapps.list`), sin tocar lo ajeno. El acceso del menú declara los tipos; quien actualiza desde una versión vieja lo recibe corregido al abrir Bandyt. En Windows se registra cada tipo y elige el usuario. En Android, además, un servicio mínimo de pestañas personalizadas (`TabsService`): sin él, muchas aplicaciones no consideran navegador a Bandyt.
- **Adelantos.** `adelantar.js` corre aislado de la página. Solo actúa con eventos reales del puntero y en el mismo sitio. Una pestaña despertada así queda en silencio y fuera del historial hasta que se la mira.
- **Errores propios.** Conexión, certificado y caída de una página tienen su pantalla, con salida segura por defecto.

## Compilar y probar

```bash
cmake -S . -B obra -G Ninja -DCMAKE_BUILD_TYPE=Release   # Qt 6.8 o posterior con WebEngine
cmake --build obra
ctest --test-dir obra
```

El actualizador de Linux se prueba con `python3 tests/scripts/prueba_actualizador.py`.

Pruebas de interfaz (X11, con `xdotool`): `tests/e2e/prueba.py`, `tests/e2e/funciones.py`, `tests/e2e/memoria.py`, `tests/e2e/buscador.py`, `tests/e2e/novedades.py`, `tests/e2e/anuncios.py`, `tests/e2e/traduccion.py`, `tests/e2e/en_windows.py` (en Windows), `tests/e2e/organizar.py`, `tests/e2e/adelantar.py`, `tests/e2e/fondo.py` (con `yieldMode=always`), `tests/e2e/sincronizar.py` (necesita compilar `android/pruebas/Telefono.kt`) y `tests/e2e/estabilidad.py`; el sitio de prueba es `tests/e2e/sitio.py`.
