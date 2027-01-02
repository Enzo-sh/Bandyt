# Bandyt para Android

Navegador liviano para Android 8 o posterior. El motor es Android System WebView (Chromium): lo trae el teléfono y se actualiza solo desde Play Store, por eso la app pesa unos cientos de KB.

**En desarrollo.** Si se cierra sola, al volver a abrirla ofrece copiar el detalle del error.

## Instalar
Descargá [Bandyt-android.apk](https://github.com/Enzo-sh/Bandyt/releases/latest/download/Bandyt-android.apk) en el teléfono, abrilo y permití instalar desde esa aplicación.

## Qué tiene
Pestañas (quedan 3 páginas vivas y el resto duerme), ventana privada en un proceso aparte, bloqueador de anuncios con las listas de EasyList, excepciones por sitio y reglas propias, traducción de páginas con Google, HTTPS primero, marcadores, historial, sugerencias, descargas con aviso para archivos riesgosos, sincronización con la PC, Quickzap con el modelo de la PC, modo lectura con voz, búsqueda por voz con el reconocedor del teléfono, miniaturas de pestañas, buscar en la página, versión de escritorio, imprimir a PDF, abrir archivos HTML e imágenes desde otras aplicaciones, «Buscar en Bandyt» al seleccionar texto, permisos por sitio, tema claro y oscuro.

## Navegador predeterminado
Menú, Ajustes, «Navegador predeterminado». Al volver atrás desde un enlace que abrió otra aplicación, se vuelve a esa aplicación.

## Límites
- **Sin probar en un teléfono real:** los archivos y los enlaces que otras aplicaciones abren como pestaña personalizada.
- **PDF:** no los muestra, los descarga; el motor de Android no trae visor.
- **Sin probar en un teléfono real:** Quickzap. Se probó el código de la app contra Bandyt en la PC.
- **Acceso a Google:** funciona, pero Google decide qué navegadores acepta y puede cambiarlo. Si falla: Menú, «Abrir en otro navegador».
- **Sincronización:** en la misma red que la PC y con Bandyt abierto en los dos. Pasa marcadores, pestañas y páginas enviadas; no historial ni contraseñas.
- **Voz:** la del teléfono.
- **Quickzap:** responde la PC, que tiene que estar prendida, con Bandyt abierto y en la misma red. Para comparar pestañas usa las que siguen vivas en el teléfono, hasta 3.
- **No tiene** grupos de pestañas, vista dividida ni búsqueda dentro de las páginas del historial.
- **Sin extensiones ni contraseñas propias.** Las contraseñas las completa el gestor del teléfono, si tiene autocompletado.
- **Traducción:** la hace Google, que recibe la dirección y el texto de la página. La versión de Linux traduce en el equipo.
- **Actualizaciones:** avisa una vez por día si hay una versión nueva; la descarga, y Android pide confirmarla.
- No guarda archivos que un sitio genera en el momento (`blob:`).

## Compilar
`KOTLINC=… ANDROID_JAR=… bash compilar.sh`. No necesita Android Studio. Usa `firma/bandyt.keystore`; si no está, crea una nueva.

**Guardá la carpeta `firma` y no la publiques.** Android solo acepta una actualización firmada con la misma clave.

## Decisiones
- **WebView y no GeckoView:** GeckoView suma decenas de MB y su propio consumo. A cambio, permitiría extensiones y probablemente el acceso a Google.
- **Sin bibliotecas externas:** solo Kotlin y Android.
- **Ventana privada:** `setDataDirectorySuffix` le da su propia carpeta de datos, que se borra al abrir y al cerrar. Necesita Android 9.
