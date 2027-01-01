<p align="center"><img src="docs/imagenes/inicio.png" alt="Página de inicio de Bandyt" width="820"></p>

# Bandyt

Navegador web liviano para Linux y Android, con una IA local que aprende de lo que le corregís.

- **Te deja el equipo libre:** mientras usás otro programa se detiene, baja su prioridad y devuelve memoria. Al volver sigue donde estaba.
- **Sin anuncios:** los bloquea en la red y en la página, con excepciones y reglas propias.
- **Privado:** bloquea rastreadores, usa HTTPS primero, traduce páginas en tu equipo y no envía estadísticas.
- **Con Quickzap:** compara tus pestañas, responde sobre la página y tus búsquedas, y también contesta en el teléfono, con un modelo que corre en tu PC.
- **Encuentra lo que leíste:** el historial busca por lo que decía la página, no solo por el título.

> **En desarrollo.** Puede tener errores. Quickzap puede cometer varios: verificá lo importante.

## Descargar

| Sistema | Archivo |
|---|---|
| Linux (x64) | [Bandyt-linux.tar.gz](https://github.com/Enzo-sh/Bandyt/releases/latest/download/Bandyt-linux.tar.gz) |
| Android 8 o posterior | [Bandyt-android.apk](https://github.com/Enzo-sh/Bandyt/releases/latest/download/Bandyt-android.apk), con su propio [README](android/README.md) |

## Instalar o actualizar en Linux

```bash
curl -LO https://github.com/Enzo-sh/Bandyt/releases/latest/download/Bandyt-linux.tar.gz
tar xzf Bandyt-linux.tar.gz && bash Bandyt/scripts/instalar.sh
```

Desde la 1.5, Bandyt avisa cuando hay una versión nueva y la instala con un clic, en Ajustes, Acerca de Bandyt.

No pide permisos de administrador. Si instalás a mano y ya tenés Bandyt, cerralo antes: se conservan marcadores, historial y ajustes. Descarga unos 250 MB y ocupa cerca de 1 GB en `~/.local/share/bandyt-app`, más otro tanto mientras guarda el motor anterior.

Si al final avisa que el sistema restringe el aislamiento de procesos, ejecutá el comando que muestra. Autoriza solo a Bandyt.

Para compilar desde el código: `bash scripts/instalar.sh --compilar`.

H.264 y AAC necesitan glibc 2.38 o posterior (Ubuntu 24.04, Pop!_OS 24.04, Debian 13, Fedora 39) y las herramientas de Debian/Ubuntu. En otros casos se instala solo el motor sin esos códecs y el instalador lo avisa.

## Instalar en Windows

```powershell
powershell -ExecutionPolicy Bypass -File scripts\instalar.ps1
```

Compila en tu equipo y necesita Visual Studio 2022 Build Tools. **No se probó en un Windows real.** Ahí no hay H.264 ni actualizaciones automáticas.

## Quickzap

La IA local viene en `extras/quickzap`. Se usa desde la barra de direcciones, con Alt+Q o seleccionando texto. Necesita Python 3.9 y [Ollama](https://ollama.com) con un modelo; si falta, el panel ofrece descargar el que mejor se adapta a tu equipo.

- Se enciende al usarla y se apaga tras 10 minutos sin uso. El modelo ocupa memoria mientras está cargado, y eso lo maneja Ollama.
- Al preguntar por una página se usan como mucho 6.000 caracteres de su texto.
- **Varias pestañas a la vez.** «Compará estos tres productos» o «resumí lo que tengo abierto»: lee hasta 8 pestañas, también las suspendidas, y cita de cuál sale cada dato. Las elegís con el botón de capas, o preguntás por un grupo desde su menú.
- **En el teléfono.** Con el teléfono vinculado, la app de Android le pregunta al modelo de tu PC por la red de tu casa, cifrado.
- **Responde sobre los resultados.** Al buscar, una ventanita muestra la respuesta con sus fuentes. Primero mira la memoria corroborada; si no alcanza, el modelo lee los resultados que ya están en pantalla. Se cambia en Ajustes, Búsqueda. Funciona con DuckDuckGo, Google, Brave, Bing, Startpage y un buscador propio; no aparece en ventanas privadas.
- **Aprende en el chat.** Si se equivoca, escribile la respuesta correcta, por ejemplo «no, mide 2345 metros», o «acordate de que…». Busca pruebas y te avisa debajo del mensaje si lo aprendió, si está en duda o si no encontró nada. Solo usa lo verificado, o lo que confirmes vos.
- **Investiga sola.** Ante una pregunta de datos, busca en la web con tu buscador y lee solo sitios confiables: organismos públicos, universidades, enciclopedias, agencias de noticias y documentación oficial. Podés sumar otros en `bandyt:memoria`. Lo que puede cambiar, como precios o cargos, lo busca cada vez y no lo guarda.
- **Reconoce preguntas parecidas.** Al verificar una corrección escribe otras formas de preguntar lo mismo, que podés quitar o ampliar. Si cambia un nombre propio o un número, la trata como otra pregunta.
- En `bandyt:memoria` ves cada corrección con sus pruebas, sumás apuntes (.txt o .md) y elegís el modelo.
- La memoria es de tu equipo. Para pasarla a otra persona, «Compartir» genera un archivo; lo que se importa entra como pendiente.
- Investigar y corroborar envía esas palabras a tu buscador y a Wikipedia. Se apaga con «Buscar en fuentes confiables». En ventanas privadas no busca ni aprende.
- En una ventana privada, la conversación se borra al cerrarla.

## Volver al motor anterior

```bash
python3 ~/.local/share/bandyt-app/motor.py volver
```

## Desinstalar

Borrá `~/.local/share/bandyt-app`, `~/.local/bin/bandyt` y `~/.local/share/applications/bandyt.desktop`. Tus datos están aparte, en `~/.local/share/bandyt`.

## Qué incluye

- **Cede los recursos.** Con otro programa adelante congela enseguida las pestañas que no se ven. Si el equipo está exigido o hay un juego, también pausa la página visible, libera memoria y descarga el modelo de Quickzap. La música, las llamadas, los videos que estés mirando y los sitios que exceptúes siguen. Se cambia en Ajustes, Rendimiento.
- **Historial por contenido.** Guarda en tu equipo el texto de las páginas que mirás unos segundos, hasta 6.000. Nunca en ventanas privadas ni en páginas con contraseña o tarjeta. Se apaga del todo, o por sitio desde el candado.
- **Actualizaciones con un clic**, firmadas. El motor web se actualiza solo.
- **Bloqueador de anuncios** con las listas EasyList, EasyPrivacy y EasyList Spanish, unas 140.000 reglas que se actualizan solas. Se apaga del todo o en un sitio, desde el candado. Con clic derecho, «Ocultar este elemento» saca lo que moleste.
- **Traducción de páginas en tu equipo**, con los modelos de Firefox y 37 idiomas. Cada idioma se descarga una vez, unos 25 MB. El texto no se envía a nadie, salvo que elijas «Abrir en Google Traductor».
- **Importar desde Chrome, Firefox y similares:** marcadores e historial con un clic, en `bandyt:marcadores`. Las contraseñas entran por el archivo CSV que exporta el otro navegador; Bandyt ofrece borrarlo al terminar.
- **PC y teléfono sincronizados:** marcadores, pestañas abiertas y «Enviar a», cifrados y sin servidores. Se vinculan con un código QR en `bandyt:dispositivos`.
- **Pestañas a tu manera:** grupos con color (Ctrl+Mayús+G), al costado de la ventana o plegadas a iconos, y vista dividida con dos páginas juntas (Ctrl+Mayús+S).
- **Modo lectura** (F9): deja solo el artículo, con letra, ancho y fondo a elección, y lo lee en voz alta marcando la frase.
- **Extensiones de Chrome** (Manifest V3), que se mantienen al día.
- **Contraseñas cifradas**, con el llavero del sistema o con una clave maestra. Un archivo cifrado las lleva a otro equipo junto con los marcadores.
- **Impresión** en papel o PDF, con selección de páginas, copias y doble faz.
- **Aviso de sitios peligrosos**, con listas que se revisan cada pocas horas en tu equipo.
- **Netflix, Disney+ y similares**, si tenés Google Chrome o Firefox instalado: el motor usa su componente Widevine.

## Limitaciones conocidas

- **Acceso a Google:** funciona en Linux, pero Google decide qué navegadores acepta y puede cambiarlo. En Android suele bloquearlo: ahí está «Abrir en otro navegador».
- **Anuncios:** los de video de YouTube y otros que vienen mezclados con el contenido pueden pasar. Las reglas que necesitan modificar el código de la página no se admiten.
- **Traducción:** es automática y puede equivocarse. Mientras traduce usa unos 650 MB, que se liberan a los 30 segundos. Entre dos idiomas que no son inglés pasa por el inglés y pierde algo de calidad.
- **Sincronización:** el teléfono y la PC tienen que estar en la misma red, con Bandyt abierto en los dos. No pasa historial ni contraseñas. Se probó con el código de la app de Android contra Bandyt, todavía no con un teléfono real.
- **Importar:** se probó con perfiles de prueba, no con cada versión de cada navegador.
- **Comparar pestañas:** de cada página entran unos 2.000 a 7.000 caracteres, los que mejor responden a la pregunta. Con páginas muy largas puede quedar algo afuera.
- **Quickzap en el teléfono:** necesita la PC prendida, con Bandyt abierto y en la misma red. Desde el teléfono no busca en la web.
- **Ceder recursos:** bajar la prioridad usa systemd, que tienen Pop!_OS, Ubuntu, Fedora y la mayoría. Sin él, todo lo demás funciona igual.
- **Voz del modo lectura:** es la del sistema. En Linux usa `speech-dispatcher` o `espeak-ng`, que suenan robóticas.
- **Motor:** es Chromium 140 con correcciones de seguridad posteriores, la base que usa Qt. En páginas muy cargadas de código, un Chromium más nuevo es más rápido: está medido en [Rendimiento](docs/RENDIMIENTO.md).
- **Video protegido:** no se probó con cada servicio, y la calidad puede quedar limitada.
- **Extensiones:** algunas usan funciones de Chrome que el motor no tiene.
- **Quickzap:** depende del modelo que uses. Aprende guardando lo que comprueba, no cambiando el modelo.

## Documentación

[Arquitectura](docs/ARQUITECTURA.md) · [Seguridad](docs/SEGURIDAD.md) · [Rendimiento](docs/RENDIMIENTO.md)

## Licencia

[MIT](LICENSE). El motor es Qt WebEngine (LGPL v3), basado en Chromium, y se descarga aparte durante la instalación. El modo lectura usa Readability, de Mozilla (Apache 2.0). El traductor es Bergamot (MPL 2.0) y las listas de anuncios son de EasyList (GPLv3 o CC BY-SA); los modelos y las listas se descargan de sus autores. La tipografía Onest usa la licencia OFL, incluida en `assets/fonts`. Quickzap tiene su [repositorio propio](https://github.com/Enzo-sh/Quickzap).
