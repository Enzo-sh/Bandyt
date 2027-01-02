# Rendimiento

## Qué se hace

| Medida | Efecto |
|---|---|
| Ceder el equipo cuando se usa otro programa | La página visible se pausa, el fondo se congela y se suspende, y el modelo de Quickzap sale de la memoria |
| Prioridad baja en segundo plano (systemd) | Si compiten, el sistema atiende primero al otro programa |
| Congelar pestañas de fondo (20 s) | Dejan de usar CPU, siguen en memoria |
| Suspender pestañas (10 min, o antes si queda menos del 10 % de RAM) | Se cierra su proceso; al volver se recargan |
| Un proceso por sitio | Menos procesos repetidos |
| Carga diferida al restaurar | Solo se carga la pestaña visible. Hasta la 1.9 se cargaban también la primera y la última usada, aunque no se vieran |
| Adelantar enlaces (65 ms de puntero quieto, mismo sitio, hasta 12 por página) | La página llega antes del clic |
| Despertar la pestaña bajo el puntero (110 ms) | Al hacer clic ya está cargada. No se hace si falta memoria |
| Bloqueo de anuncios, con unas 140.000 reglas compactas (2,5 MB) | Lo que no se descarga no consume. Unos 5 µs por pedido |
| Cursor de la barra que deja de parpadear a los pocos segundos | De 4 % a 0 % de procesador en reposo, sin placa de video |
| Menos reservas de memoria del proceso principal | Unos 27 MB menos recién abierto |
| El traductor vive en su proceso y se cierra a los 30 segundos | 650 MB mientras traduce, nada después |
| Sin proceso de repuesto | Chromium deja uno abierto de más; abrir un sitio nuevo puede tardar un instante más |
| Devolver memoria al cerrar pestañas y al minimizar | Vuelve al sistema en vez de quedar reservada |
| Dibujo y video en la placa | Menos procesador y menos RAM, si hay una placa compatible |
| Sin temporizadores en reposo | La interfaz no se redibuja si nada cambia |

No se suspenden pestañas con audio, fijadas (solo se congelan), marcadas como excepción, ni con formularios a medio completar. Tampoco las que el motor informa como ocupadas.

## Adelantos, versión 2.0

Con un servidor de prueba que tarda 0,7 s en contestar, desde el clic hasta ver la página:

| | Sin adelanto | Con el puntero apoyado |
|---|---|---|
| Enlace del mismo sitio | 755 ms | 106 ms |
| Lo mismo en un sitio que no deja agregar guiones | | 107 ms |
| Pestaña suspendida | 700 ms o más | 107 ms |

La ganancia es el tiempo que el puntero estuvo sobre el enlace antes del clic, hasta cubrir lo que tarda el sitio. Se usan las reglas de especulación de Chromium: probadas contra `<link rel=prefetch>` y `fetch`, son las únicas que sirven cuando el sitio pide no guardar en caché.

Para el inicio también se probó leer la interfaz en otro hilo mientras arranca el motor, y mostrar la ventana después de pedir la página. Las dos empeoraron el resultado y no se usan. Casi la mitad del inicio, unos 125 ms, es Chromium creando sus procesos.

## Con otro programa adelante, versión 1.8

Cuatro páginas pesadas (60 MB cada una y una tarea que ocupa 40 % de un núcleo), la ventana del navegador a la vista detrás de otra, y un programa que usa los dos núcleos. Un minuto después de cambiar de ventana. Cuatro corridas por navegador, con diferencias menores al 3 %; los MB son memoria propia.

| | Procesador | Memoria |
|---|---|---|
| Bandyt 1.8 | 0 % | 254 a 262 MB |
| Chromium 159 | 43 % de un núcleo | 643 MB |

- Bandyt cede a los 15 segundos. Hasta entonces la página visible sigue.
- Si ningún otro programa exige el equipo, la página visible no se pausa y gasta lo mismo que en Chromium.
- Con la ventana minimizada: 0 %, contra 4,6 % de Bandyt 1.7 y 5 % de Chromium.
- Chromium tiene su propio ahorro de memoria, que actúa más tarde que este minuto.
- Cuánto más rápido va el otro programa no se pudo medir bien: en la máquina de prueba varía más por sí solo que por el navegador. El efecto de la prioridad baja tampoco, porque ahí no hay systemd; se comprobó que Bandyt la pide y la devuelve.

## En uso, versión 1.9

Linux, 2 núcleos, **sin placa de video**, páginas de prueba locales, listas de anuncios completas cargadas. Chromium 159 sin extensiones, en la misma máquina. Dos corridas por caso, con diferencias de hasta 5 %. «Propia» es la memoria residente menos la compartida; «total» reparte la compartida entre los procesos (PSS) e incluye las bibliotecas.

| Situación | Bandyt, propia | Chromium, propia | Bandyt, total | Chromium, total |
|---|---|---|---|---|
| Recién abierto | 150 a 157 MB, 4 procesos | 337 MB, 14 procesos | 300 MB | 424 MB |
| Una página simple | 167 a 174 MB, 5 procesos | 338 MB, 14 procesos | 375 MB | 429 MB |
| 8 pestañas de 60 MB | 830 a 837 MB, 12 procesos | 977 MB, 20 procesos | 983 MB | 984 MB |

Con muchas pestañas pesadas el total queda igualado: pesan las páginas, no el navegador. Unos 50 MB del total de Bandyt son el dibujo por software, que con una placa de video no se usa igual. Con esas 8 pestañas, Bandyt usa 41 % de un núcleo y Chromium 47 %. En reposo, sin páginas que trabajen, usa 0 %.

**Velocidad en páginas.** Milisegundos, mediana; menos es mejor:

| Prueba | Bandyt 1.8 | Bandyt 1.9 | El motor de Qt solo, sin Bandyt | Chromium 159 |
|---|---|---|---|---|
| JavaScript | 94 | 101 | 98 | 79 |
| Crear y medir 8.000 elementos | 229 | 216 | 209 | 147 |
| JSON | 57 | 57 | 54 | 32 |

- El motor es Chromium 140 compilado por Qt, y en cálculo queda detrás de Chromium 159. **Bandyt no puede ser más rápido que su motor**, pero quedó casi pegado a él.
- En la 1.9 el bloqueador dejó de anotar cada cambio de la página: la revisa de a tandas, y cada vez menos si está quieta. Eso bajó de unos 20 a unos 7 ms lo que agrega al crear 8.000 elementos.
- Se probaron otras opciones de JavaScript del motor (compilar antes, más memoria nueva, optimizador nuevo) y el motor que distribuye Qt. Ninguna cambió el resultado más que el error de medición.
- En sitios con publicidad, lo que no se descarga compensa una parte; eso no se midió con sitios reales.

## Entre versiones

| Recién abierto | 8 pestañas de 60 MB |
|---|---|
| 1.1: 153 MB | 908 MB |
| 1.2: 156 MB | 874 MB |
| 1.6: 148 MB | 844 MB |
| 1.8: 149 MB | 856 MB |
| 1.9: 150 a 157 MB | 834 MB |

Abrir y cerrar 120 pestañas dejó entre 233 y 275 MB, sin tendencia a subir (medido en la 1.2). Con el motor de respaldo, sin H.264, una página que queda abierta retiene unos 1,5 MB por cada pestaña del mismo sitio que se abre y se cierra, y la última comprobación de `estabilidad.py` falla.

## Sin medir

La aceleración de video y el modo de máximo rendimiento **no se probaron con una placa real**. En Ajustes, Rendimiento, el botón Diagnóstico muestra qué está usando el motor. En NVIDIA, el video por placa necesita además el paquete `nvidia-vaapi-driver`.
