# Rendimiento

## Qué se hace

| Medida | Efecto |
|---|---|
| Congelar pestañas de fondo (1 min) | Dejan de usar CPU, siguen en memoria |
| Suspender pestañas (10 min, o antes si queda menos del 10 % de RAM) | Se cierra su proceso; al volver se recargan |
| Un proceso por sitio | Menos procesos repetidos |
| Carga diferida al restaurar | Solo se carga la pestaña visible |
| Bloqueo de 99 dominios de publicidad y rastreo | Lo que no se descarga no consume |
| Sin proceso de repuesto | Chromium deja uno abierto de más; abrir un sitio nuevo puede tardar un instante más |
| Devolver memoria al cerrar pestañas y al minimizar | Vuelve al sistema en vez de quedar reservada |
| Dibujo y video en la placa | Menos procesador y menos RAM, si hay una placa compatible |
| Sin temporizadores en reposo | La interfaz no se redibuja si nada cambia |

No se suspenden pestañas con audio, fijadas (solo se congelan), marcadas como excepción, ni con formularios a medio completar. Tampoco las que el motor informa como ocupadas.

## Mediciones de la versión 1.1

La 1.2 dio valores parecidos: 156 MB recién abierto y 874 MB con las 8 pestañas pesadas. Con el motor con H.264, abrir y cerrar 120 pestañas dejó entre 233 y 275 MB, sin tendencia a subir. Con el motor de respaldo, sin H.264, una página que queda abierta retiene unos 1,5 MB por cada pestaña del mismo sitio que se abre y se cierra, y la última comprobación de `estabilidad.py` falla; pasa igual en la 1.1.

Memoria privada (residente menos compartida) de todos los procesos. Linux, 2 núcleos, **sin placa de video**: en un equipo real los valores van a cambiar. Son pocas corridas con páginas de prueba locales. Chromium se midió con la versión 1.0, en la misma máquina.

| Situación | Bandyt | Chromium |
|---|---|---|
| Recién abierto | 153 MB, 4 procesos | 380 MB, 17 procesos |
| Dos páginas simples de sitios distintos | 205 MB (218 antes de quitar el proceso de repuesto) | no se midió |
| 8 pestañas de 60 MB cada una | 908 MB, 13 procesos | 1059 MB, 25 procesos |
| Las mismas 8, suspendidas | 282 MB, 5 procesos | no se midió |
| Tras abrir y cerrar 60 pestañas | 290 a 301 MB (351 a 386 en la 1.0) | no se midió |

El aislamiento por sitio y los códecs suman algo de memoria frente a la 1.0 con muchas pestañas abiertas.

La aceleración de video y el modo de máximo rendimiento **no se probaron con una placa real**. En Ajustes, Rendimiento, el botón Diagnóstico muestra qué está usando el motor. En NVIDIA, el video por placa necesita además el paquete `nvidia-vaapi-driver`.
