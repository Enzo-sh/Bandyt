# Seguridad

La base es la de Chromium: cada página corre en un proceso aislado, sin acceso al equipo. Sobre eso, Bandyt agrega:

| Protección | Cómo funciona | Por defecto |
|---|---|---|
| Aislamiento por sitio | Un proceso por sitio, también en contenido incrustado | Sí |
| Conexiones seguras | Entra por HTTPS y pide permiso si el sitio no lo admite. No se aplica a la red local | Sí |
| Sitios peligrosos | URLhaus, OpenPhish y PhishTank, reunidas por el proyecto malware-filter. Se consultan en el equipo: no se envía ninguna dirección | Sí |
| Anuncios y rastreadores | EasyList, EasyPrivacy y EasyList Spanish. Una regla solo puede bloquear u ocultar: no ejecuta código | Sí |
| Traducción | En el equipo. Solo sale si elegís abrir la página en Google Traductor | Cuando la pedís |
| Descargas riesgosas | Los programas quedan con otra extensión hasta que los confirmes | Sí |
| Direcciones que imitan a otras | Si mezclan alfabetos se muestran en su forma técnica (`xn--`) | Siempre |
| Adelantar enlaces | Solo del mismo sitio, que ya sabe que estás ahí. Recibe el pedido aunque no hagas clic | Sí, se puede apagar |
| DNS cifrado | Quad9, Cloudflare o Google | No: cambia quién ve tus consultas |
| Permisos | Se pregunta siempre; se revisan en Ajustes | Sí |

## Quickzap

El texto de páginas, apuntes y memorias ajenas se le pasa al modelo marcado como material de consulta. Eso reduce el riesgo de que una página le dé órdenes, no lo elimina; Quickzap no puede actuar en el navegador ni en tu equipo. Lo mismo vale para las pestañas que compara y las preguntas del teléfono. Una corrección sin verificar nunca se usa, y las ventanas privadas no guardan nada.

## Texto de las páginas

- Está en `bandyt.db`, en una carpeta que solo lee tu usuario, sin cifrar, igual que el historial de cualquier navegador.
- No se guarda en ventanas privadas ni si la página tiene un campo de contraseña o de tarjeta. Para un correo o un banco, apagalo en el candado del sitio.
- Borrar una página, un rango o todo el historial borra también su texto.

## Contraseñas

- Cifradas con AES-256-GCM. La clave la guarda el llavero del sistema, no Bandyt. Si no hay llavero, la protege una clave maestra que elegís (scrypt, 64 MB); si la olvidás, no se pueden recuperar.
- La copia para otro equipo va cifrada igual, con una frase propia.
- Cada una está atada a su sitio y usuario: copiada a otro, no se abre.
- El guion que completa los formularios corre en un mundo aislado que la página no puede leer. Solo actúa en el documento principal y en el sitio exacto.
- Se completan solas únicamente en HTTPS y si hay un solo usuario guardado. En ventanas privadas, nunca.
- Al copiar una, se borra del portapapeles a los 30 segundos.
- Quien use tu sesión del sistema abierta puede verlas, igual que en Chrome sin contraseña maestra.
- Al importar desde un CSV, ese archivo tiene las contraseñas a la vista. Bandyt ofrece borrarlo.

## Sincronización

- Solo responde a equipos de la red local, y solo si hay un teléfono vinculado o estás vinculando uno.
- El QR lleva una clave de un solo uso, que no viaja por la red. Después hay que aceptar el teléfono en la PC.
- Cada teléfono tiene su clave AES-256-GCM. Cada mensaje está atado a su función: una respuesta no sirve como pedido. Los pedidos van numerados, y uno capturado y repetido se rechaza.
- Las preguntas a Quickzap usan otra numeración y otra función. Cada parte de la respuesta está atada al pedido y a su lugar: si alguien quita o cambia una, el teléfono lo nota. Se apaga en `bandyt:dispositivos`.
- No se comparten historial, contraseñas ni ventanas privadas. Se pueden excluir las pestañas.
- La página que abre el QR llega por HTTP, sin cifrar. Vinculá en una red de confianza, no en la de un bar.
- Desvincular borra la clave. Quien copie la carpeta de datos de la PC se lleva también esas claves.

## De dónde sale el motor

Qt WebEngine se toma de la rama en desarrollo de Ubuntu, que incluye los códecs. `scripts/motor.py` valida la firma del repositorio y la suma de cada paquete.

Ese motor pide una glibc más nueva por unas pocas funciones matemáticas (`sinh`, `acosf` y similares). El instalador cambia esa exigencia por la versión que tu sistema ya tiene. Si apareciera cualquier otra función, lo rechaza.

Una actualización se arma aparte, carga una página de prueba y recién entonces reemplaza a la anterior, que queda guardada.

En Windows, el motor es el que publica Qt, y viene dentro del instalador: recibe correcciones con cada versión de Bandyt.

## Instaladores

- **El de Windows no tiene una firma comercial**, que se paga por año. Por eso Windows avisa al abrirlo. La suma SHA-256 está en `version.json`, que sí va firmado.
- El permiso de AppArmor que pone el `.deb` alcanza solo a los programas de la carpeta del motor de Bandyt. Esa carpeta es del usuario: otro programa tuyo podría ponerse ahí y usar ese permiso, que solo permite crear aislamientos.

## Actualizaciones de Bandyt

Cada versión lleva una ficha (`version.json`) firmada con RSA de 3072 bits. La clave privada no está en GitHub: quien entrara a la cuenta no podría hacer pasar una versión falsa. Se comprueban la firma, la suma del archivo y que la versión sea posterior; después se arma aparte, se prueba, y recién entonces reemplaza a la anterior, que queda guardada. En Windows, `scripts/windows.py` hace las mismas comprobaciones antes de correr el instalador nuevo. En Android lo garantiza el sistema, que solo acepta la misma firma que la app instalada.
