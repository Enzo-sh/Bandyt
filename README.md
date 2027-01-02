<p align="center"><img src="docs/imagenes/inicio.png" alt="Página de inicio de Bandyt" width="820"></p>

# Bandyt

Navegador web liviano para Linux, Windows y Android, con una IA local que aprende de lo que le corregís.

- **Te deja el equipo libre:** mientras usás otro programa se detiene, baja su prioridad y devuelve memoria. Al volver sigue donde estaba.
- **Sin anuncios:** los bloquea en la red y en la página, con excepciones y reglas propias.
- **Privado:** bloquea rastreadores, usa HTTPS primero, traduce páginas en tu equipo y no envía estadísticas.
- **Con Quickzap:** compara tus pestañas, responde sobre la página y tus búsquedas, y también contesta en el teléfono, con un modelo que corre en tu PC.
- **Se adelanta:** al apoyar el puntero en un enlace del mismo sitio o en una pestaña suspendida, la página ya viene en camino.
- **Encuentra lo que leíste:** el historial busca por lo que decía la página, no solo por el título.

> **En desarrollo.** Puede tener errores. Quickzap puede cometer varios: verificá lo importante.

## Descargar

| Sistema | Archivo | Cómo se instala |
|---|---|---|
| Ubuntu, Pop!_OS, Mint, Debian | [Bandyt-linux.deb](https://github.com/Enzo-sh/Bandyt/releases/latest/download/Bandyt-linux.deb) | Doble clic |
| Windows 10 y 11 (64 bits) | [Bandyt-windows.exe](https://github.com/Enzo-sh/Bandyt/releases/latest/download/Bandyt-windows.exe) | Doble clic. Windows avisa que no lo conoce: «Más información», «Ejecutar de todas formas» |
| Otros Linux (x64) | [Bandyt-linux.tar.gz](https://github.com/Enzo-sh/Bandyt/releases/latest/download/Bandyt-linux.tar.gz) | [Por terminal](#instalar-por-terminal-en-linux) |
| Android 8 o posterior | [Bandyt-android.apk](https://github.com/Enzo-sh/Bandyt/releases/latest/download/Bandyt-android.apk) | Abrirlo en el teléfono. [Más detalles](android/README.md) |

En Linux, la primera vez descarga el motor web, unos 250 MB. Después, Bandyt avisa cuando hay una versión nueva y la instala con un clic.

## Qué puede hacer

| | Linux | Windows | Android |
|---|---|---|---|
| Bloquear anuncios y rastreadores | Sí | Sí | Sí |
| Traducir páginas | En tu equipo, 37 idiomas | En tu equipo, 37 idiomas | Con Google |
| Modo lectura, con voz | Sí | Sí | Sí |
| Marcadores y pestañas en común, «Enviar a» | Sí | Sí | Sí |
| Quickzap | Sí | Sí | Con el modelo de tu PC |
| Ventanas privadas | Sí | Sí | Sí, desde Android 9 |
| Historial que busca dentro de las páginas | Sí | Sí | No |
| Grupos, pestañas al costado y vista dividida | Sí | Sí | No |
| Programa predeterminado | Enlaces, HTML, PDF, imágenes, audio y video web, correo | Lo mismo; Windows pide elegirlo en su Configuración | Enlaces, HTML e imágenes |
| Extensiones de Chrome | Sí | Sí | No |
| Guardar contraseñas | Sí, cifradas | Sí, cifradas | Las completa el gestor del teléfono |
| Videos en H.264, los más comunes | Sí | No: solo VP9 y AV1, que usa YouTube | Sí |
| Elegir la impresora desde Bandyt | Sí | No: guarda un PDF | Sí |
| Iniciar sesión en Google | Sí | No se probó | Sí |
| Netflix, Disney+ y similares | Si tenés Chrome o Firefox instalado | No se probó | No se probó |

- **Cede los recursos.** Con otro programa adelante congela enseguida las pestañas que no se ven. Si el equipo está exigido o hay un juego, también pausa la página visible, devuelve memoria y saca de la memoria el modelo de Quickzap. Siguen la música, las llamadas, los videos que estés mirando y los sitios que exceptúes. Se cambia en Ajustes, Rendimiento.
- **Historial por contenido.** Guarda en tu equipo el texto de las páginas que mirás unos segundos, hasta 6.000. Nunca en ventanas privadas ni en páginas con contraseña o tarjeta. Se apaga del todo, o por sitio desde el candado.
- **Anuncios.** Usa EasyList, EasyPrivacy y EasyList Spanish, unas 140.000 reglas que se actualizan solas. Se apaga del todo o en un sitio, desde el candado. Con clic derecho, «Ocultar este elemento» saca lo que moleste.
- **Traducción.** Usa los modelos de Firefox. Cada idioma se descarga una vez, unos 25 MB. El texto no se envía a nadie, salvo que elijas «Abrir en Google Traductor».
- **Bandyt como predeterminado.** En Ajustes, Acerca de Bandyt: para todo o eligiendo para qué. Las direcciones de correo abren un mensaje nuevo en Gmail, Outlook o Yahoo.
- **Adelantar páginas.** Con el puntero quieto sobre un enlace del mismo sitio, pide esa página. No toca los de cerrar sesión, comprar, borrar o descargar, ni los que llevan datos en la dirección. Se apaga en Ajustes, Rendimiento.
- **Importar** marcadores e historial de Chrome, Chromium, Edge, Brave, Vivaldi, Opera y Firefox, en `bandyt:marcadores`. Las contraseñas entran por el archivo CSV que exporta el otro navegador; Bandyt ofrece borrarlo al terminar.
- **PC y teléfono.** Se vinculan con un código QR en `bandyt:dispositivos`. Va directo de un equipo al otro, cifrado y sin servidores.
- **Pestañas.** Grupos con color (Ctrl+Mayús+G), al costado de la ventana o plegadas a iconos, y dos páginas juntas (Ctrl+Mayús+S).
- **Modo lectura** (F9), con letra, ancho y fondo a elección. Lee en voz alta y marca la frase.
- **Contraseñas** con el llavero del sistema o con una clave maestra. Un archivo cifrado las lleva a otro equipo junto con los marcadores.
- **Actualizaciones con un clic**, firmadas. En Linux, el motor web se actualiza solo; en Windows, con cada versión de Bandyt.
- También: impresión en papel o PDF, aviso de sitios peligrosos y extensiones de Manifest V3, que se mantienen al día.

## Qué no puede hacer

- **Ser más rápido que Chromium dentro de las páginas.** El motor es Chromium 140, con correcciones de seguridad posteriores, y un Chromium más nuevo calcula más rápido.
- **Ahorrar mucha memoria mientras usás muchas páginas pesadas.** Ahí pesan las páginas, y el total queda igual que en Chromium. La diferencia aparece con pocas pestañas o cuando usás otro programa.
- **Avisarte desde una página en pausa.** WhatsApp Web y otros pueden no notificar mientras usás otro programa. Se evita con «No suspender este sitio», en el candado.
- **Adelantar enlaces a otros sitios.** Les avisaría que pasaste por ahí. Con esos, la conexión empieza recién al apretar.
- **Bloquear todos los anuncios.** Los que vienen mezclados con el contenido pueden pasar. No se admiten las reglas que modifican el código de la página.
- **Sincronizar por internet.** El teléfono y la PC tienen que estar en la misma red, con Bandyt abierto en los dos. Tampoco pasan el historial ni las contraseñas.
- **Usar Quickzap en el teléfono sin la PC.** Además, desde el teléfono no busca en la web.
- **Leer páginas enteras al comparar.** De cada una entran unos 2.000 a 7.000 caracteres, los que mejor responden a la pregunta.
- **Asegurar que Quickzap acierte.** Depende del modelo que uses. Aprende guardando lo que comprueba, no cambiando el modelo.
- **Traducir sin errores.** Mientras traduce usa unos 650 MB, que devuelve a los 30 segundos. Entre dos idiomas que no son inglés pasa por el inglés y pierde algo de calidad.
- **Sonar natural al leer.** En Linux la voz es la del sistema, `speech-dispatcher` o `espeak-ng`, y suena robótica.
- **Correr todas las extensiones.** Algunas usan funciones de Chrome que el motor no tiene.
- **Garantizar el acceso a Google.** Funciona en Linux y en Android, pero Google decide qué navegadores acepta y puede cambiarlo.

### Qué está probado y qué no

En Windows, cada cambio se instala y se usa de forma automática en un Windows Server 2022 de GitHub: navegar, bloquear anuncios, Quickzap, abrir enlaces y archivos de otros programas, maximizar, actualizar y desinstalar. **Falta que alguien lo use en una PC con Windows 10 u 11.** El resto de las funciones usa el mismo código que en Linux, pero no se probó ahí.

Sin probar: enviar un correo desde Gmail, Outlook o Yahoo al tocar una dirección, los archivos y las pestañas personalizadas en un teléfono real, Quickzap con un teléfono real (se probó el código de la app contra Bandyt), la pausa con un juego real o durante una llamada, la aceleración con una placa de video, la importación con cada versión de cada navegador y cada servicio de video protegido.

## Mediciones

Memoria y procesador de la versión 1.9, y adelantos de la 2.0, contra Chromium 159, en la misma máquina: Linux, 2 núcleos, sin placa de video, con páginas de prueba. Memoria propia de cada navegador.

| Situación | Bandyt | Chromium |
|---|---|---|
| Recién abierto | **150 MB** | 337 MB |
| Una página simple | **170 MB** | 338 MB |
| 8 pestañas pesadas, en uso | **834 MB, 41 % de un núcleo** | 977 MB, 47 % |
| 4 pesadas, usando otro programa que exige el equipo | **260 MB, 0 % de procesador** | 643 MB, 43 % de un núcleo |
| Crear y medir 8.000 elementos en una página | 216 ms | **147 ms** |
| Abrir un enlace con el puntero apoyado, en un servidor que tarda 0,7 s | **0,1 s** | sin medir |
| Volver a una pestaña suspendida, mismo servidor | **0,1 s** (antes 0,7 s) | sin medir |

Contando también las bibliotecas compartidas, con 8 pestañas pesadas los dos usan lo mismo: 983 MB y 984 MB. El detalle y cómo se midió están en [Rendimiento](docs/RENDIMIENTO.md).

## Instalar por terminal en Linux

```bash
curl -LO https://github.com/Enzo-sh/Bandyt/releases/latest/download/Bandyt-linux.tar.gz
tar xzf Bandyt-linux.tar.gz && bash Bandyt/scripts/instalar.sh
```

No pide permisos de administrador. Si ya tenés Bandyt, cerralo antes: se conservan marcadores, historial y ajustes. Ocupa cerca de 1 GB en `~/.local/share/bandyt-app`, más otro tanto mientras guarda el motor anterior.

Si al final avisa que el sistema restringe el aislamiento de procesos, ejecutá el comando que muestra. Autoriza solo a Bandyt. Con el `.deb` no hace falta.

H.264 y AAC necesitan glibc 2.38 o posterior (Ubuntu 24.04, Pop!_OS 24.04, Debian 13, Fedora 39) y las herramientas de Debian/Ubuntu. En otros casos se instala solo el motor sin esos códecs y el instalador lo avisa.

Para compilar desde el código: `bash scripts/instalar.sh --compilar` en Linux, `instaladores\windows\armar.ps1` en Windows.

## Quickzap

La IA local viene en `extras/quickzap`. Se usa desde la barra de direcciones, con Alt+Q o seleccionando texto. Necesita [Ollama](https://ollama.com) con un modelo (y Python 3.9 en Linux; en Windows ya viene); si falta, el panel ofrece descargar el que mejor se adapta a tu equipo.

- Se enciende al usarla y se apaga tras 10 minutos sin uso. El modelo ocupa memoria mientras está cargado; Bandyt lo saca de la memoria cuando otro programa necesita el equipo.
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

## Volver al motor anterior en Linux

```bash
python3 ~/.local/share/bandyt-app/motor.py volver
```

## Desinstalar

- **Windows:** Configuración, Aplicaciones.
- **Linux con el `.deb`:** desde la tienda, o `sudo apt remove bandyt`. Después borrá `~/.local/share/bandyt-app`, que tiene el motor.
- **Linux por terminal:** borrá esa misma carpeta, `~/.local/bin/bandyt` y `~/.local/share/applications/bandyt.desktop`.

Tus datos están aparte: en `~/.local/share/bandyt`, o `%LOCALAPPDATA%\bandyt` en Windows.

## Documentación

[Arquitectura](docs/ARQUITECTURA.md) · [Seguridad](docs/SEGURIDAD.md) · [Rendimiento](docs/RENDIMIENTO.md)

## Licencia

[MIT](LICENSE). El motor es Qt WebEngine (LGPL v3), basado en Chromium, y se descarga aparte durante la instalación. El modo lectura usa Readability, de Mozilla (Apache 2.0). El traductor es Bergamot (MPL 2.0) y las listas de anuncios son de EasyList (GPLv3 o CC BY-SA); los modelos y las listas se descargan de sus autores. La tipografía Onest usa la licencia OFL, incluida en `assets/fonts`. Quickzap tiene su [repositorio propio](https://github.com/Enzo-sh/Quickzap).
