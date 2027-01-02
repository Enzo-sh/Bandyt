#!/usr/bin/env python3
"""Sitio local para las pruebas: páginas, descargas, permisos, errores y rastreo."""
import http.server, json, ssl, threading, time, sys, base64
P = {
 '/': '<title>Página uno</title><h1>Uno</h1><a id=a href="/dos">dos</a> <a id=b target=_blank href="/tres">tres</a><p>palabra palabra Palabra</p>',
 '/dos': '<title>Página dos</title><h1>Dos</h1>',
 '/tres': '<title>Página tres</title><h1>Tres</h1>',
 '/form': '<title>Formulario</title><textarea id=t autofocus style="width:600px;height:300px"></textarea>',
 '/salir': '<title>Sin guardar</title><input id=i autofocus><script>addEventListener("beforeunload",e=>{e.preventDefault()});</script>',
 '/dialogos': '<title>Diálogos</title><script>setTimeout(()=>{document.title="r:"+prompt("¿Tu nombre?","nadie")},300)</script>',
 '/permiso': '<title>Permiso</title><script>Notification.requestPermission().then(r=>document.title="p:"+r)</script>',
 '/noti': '<title>Noti</title><script>new Notification("Hola",{body:"desde la página"});document.title="n:"+Notification.permission</script>',
 '/popup': '<title>Popup</title><script>setTimeout(()=>{document.title="w:"+(window.open("/dos")===null)},300)</script>',
 '/pantalla': '<title>Pantalla</title><body onclick="document.documentElement.requestFullscreen()" style="height:100vh;background:#355">clic</body>',
 '/codecs': '<title>c</title><script>const v=document.createElement("video");document.title=["video/webm;codecs=vp9","video/mp4;codecs=av01.0.05M.08","video/mp4;codecs=avc1.42E01E","audio/mp4;codecs=mp4a.40.2","audio/mpeg"].map(c=>c.split(/[;=]/).pop()+":"+(v.canPlayType(c)||"no")).join(" ")+" gl:"+!!document.createElement("canvas").getContext("webgl2")</script>',
 '/rastreo': '<title>r</title><script>Promise.all(["https://www.google-analytics.com/a.js","http://localhost:8123/dos"].map(u=>fetch(u,{mode:"no-cors"}).then(()=>"ok",()=>"no"))).then(r=>document.title="f:"+r)</script>',
 '/video': '<title>Video</title><video id=v src=/muestra.mp4 autoplay muted></video><script>v.onerror=()=>document.title="v:error";setInterval(()=>{if(v.currentTime>1)document.title="v:"+v.videoWidth+" audio:"+(v.webkitAudioDecodedByteCount>0)},200)</script>',
 '/entrar': '<title>Entrar</title><form action=/adentro method=post><input name=u id=u autofocus><input type=password name=p id=p><button>Entrar</button></form><script>setInterval(()=>{if(p.value)document.title="e:"+u.value+":"+p.value.length},200)</script>',
 '/adentro': '<title>Sesión iniciada</title><h1>Hola</h1>',
 '/nota': '<title>Nota</title><article><h1>El mapache</h1><p>' + 'El mapache es un animal nocturno que vive cerca del agua. ' * 12 + '</p></article>',
 '/cerro': '<title>El cerro Azul</title><article><h1>Cerro Azul</h1><p>El cerro Azul queda en el valle. Su cumbre está a 2345 metros sobre el nivel del mar. Se sube en un día.</p></article>',
 '/buscar': '<title>Resultados</title><body style="font-family:sans-serif;margin:30px 60px;width:640px"><div id=r></div><script>const R=[["Cerro Azul, guía de ascenso","http://127.0.0.1:8123/cerro","Su cumbre está a 2345 metros sobre el nivel del mar. Se llega por el sendero norte."],["Los cerros más altos del valle","http://127.0.0.2:8123/cerro","El cerro Azul, con 2345 metros, es el más alto del valle y se puede subir todo el año."],["Cómo llegar al cerro","http://c.prueba:8123/dos","Desde el pueblo hay 12 kilómetros de camino de ripio en buen estado hasta la base del cerro."]];setTimeout(()=>{r.innerHTML=R.map(x=>`<article style="margin:26px 0"><h2 style="margin:0;font-size:19px"><a href="${x[1]}">${x[0]}</a></h2><p>${x[2]}</p></article>`).join("")},900)</script>',
 '/diario': '<title>Diario</title><style>.caja{width:300px;height:60px;background:#fc8;margin:6px}</style><h1>Diario</h1><div id=a class="caja ad-banner">genérico</div><div id=b class="caja propio-aviso">del sitio</div><iframe id=c src="http://avisos.prueba:8123/dos" style="width:300px;height:60px"></iframe><div id=d class="caja nota">Nota que se queda</div><div id=f class="caja">Lo oculto a mano</div><script>const v=x=>getComputedStyle(x).display!="none"?"si":"no";let g="";fetch("/publi/aviso.js").then(()=>g="ok",()=>g="no");setTimeout(()=>{const e=document.createElement("div");e.id="e";e.className="caja ad-banner";e.textContent="tarde";document.body.append(e)},700);setInterval(()=>{const k=document.getElementById("e");document.title="a:"+v(a)+" b:"+v(b)+" c:"+v(c)+" d:"+v(d)+" e:"+(k?v(k):"?")+" f:"+v(f)+" red:"+g},200)</script>',
 '/ingles': '<html lang="es"><title>The weather tomorrow</title><body style="font:16px sans-serif;width:720px;margin:20px"><h1 id=h>The weather will be cold tomorrow</h1><p id=p>Read <b id=n>the full article</b> on <a id=k href="/dos">our website</a> before you leave the house.</p><p>The scientists have said that the winter is going to be long, and that people should be ready for the snow.</p><pre id=c>the code stays the same</pre><input id=i placeholder="Search the site"><div id=x></div><div style="height:4000px"></div><p id=z>This sentence is at the very bottom of the page and it is not visible.</p><script>const b0=n;k.onclick=e=>{e.preventDefault();document.body.dataset.clic="si"};setTimeout(()=>{x.innerHTML="<p id=y>The news arrived late because of the storm.</p>"},6000);window.estado=()=>JSON.stringify({h:h.textContent,p:p.textContent,k:k.textContent,c:c.textContent,i:i.placeholder,t:document.title,y:window.y&&y.textContent,z:z.textContent,mismo:b0===document.getElementById("n")})</script></html>',
 '/frances': '<html lang="fr"><title>Le chat</title><h1 id=h>Le chat dort sur la chaise</h1><p>Les enfants jouent dehors pendant que le chat dort dans la maison avec son ami. Il est tard et il ne fait pas froid.</p></html>',
 '/producto1': '<title>Notebook Aconcagua</title><h1>Notebook Aconcagua</h1><p>Precio: $ 900.000. Memoria: 16 GB. Garantía de 12 meses.</p><p>'+'El local atiende todos los días y responde las consultas. '*20+'</p>',
 '/producto2': '<title>Notebook Lanin</title><h1>Notebook Lanin</h1><p>Precio: $ 750.000. Memoria: 8 GB. Garantía de 12 meses.</p><p>'+'El local atiende todos los días y responde las consultas. '*20+'</p>',
 '/producto3': '<title>Notebook Fitz Roy</title><h1>Notebook Fitz Roy</h1><p>Precio: $ 820.000. Memoria: 32 GB. Garantía de 12 meses.</p><p>'+'El local atiende todos los días y responde las consultas. '*20+'</p>',
 '/suena': '<title>Suena</title><body style="height:90vh" onclick="if(!window.c){c=new AudioContext();o=c.createOscillator();o.connect(c.destination);o.start()}"><h1 id=h>0</h1><script>let n=0;setInterval(()=>h.textContent=++n,60)</script>',
 '/mirando': '<title>Mirando</title><video id=v muted autoplay style="width:900px;height:500px"></video><h1 id=h>0</h1><script>const k=document.createElement("canvas");k.width=90;k.height=50;const g=k.getContext("2d");let n=0;setInterval(()=>{h.textContent=++n;g.fillStyle="hsl("+n%360+",70%,50%)";g.fillRect(0,0,90,50)},60);v.srcObject=k.captureStream()</script>',
 '/movida': '<title>Movida</title><h1 id=h>0</h1><script>let n=0;setInterval(()=>{const t=performance.now();while(performance.now()-t<30);h.textContent=++n},60)</script>',
 '/articulo': '<html lang="es"><title>El zorro del monte | Diario</title><style>nav{background:#eee}</style><nav><a href=/dos>Inicio</a> <a href=/dos>Deportes</a></nav><aside>Publicidad lateral</aside><article><h1>El zorro del monte</h1><p>Parrafo 1. El zorro gris vive en los montes y pastizales de la region, donde caza de noche y descansa de dia entre los arbustos. Los vecinos lo ven seguido cerca de los caminos, sobre todo en invierno. Nadie sabe bien cuantos quedan, pero los guardaparques creen que son muchos.</p><p>Parrafo 2. El zorro gris vive en los montes y pastizales de la region, donde caza de noche y descansa de dia entre los arbustos. Los vecinos lo ven seguido cerca de los caminos, sobre todo en invierno. Nadie sabe bien cuantos quedan, pero los guardaparques creen que son muchos.</p><p>Parrafo 3. El zorro gris vive en los montes y pastizales de la region, donde caza de noche y descansa de dia entre los arbustos. Los vecinos lo ven seguido cerca de los caminos, sobre todo en invierno. Nadie sabe bien cuantos quedan, pero los guardaparques creen que son muchos.</p><p>Parrafo 4. El zorro gris vive en los montes y pastizales de la region, donde caza de noche y descansa de dia entre los arbustos. Los vecinos lo ven seguido cerca de los caminos, sobre todo en invierno. Nadie sabe bien cuantos quedan, pero los guardaparques creen que son muchos.</p><p>Parrafo 5. El zorro gris vive en los montes y pastizales de la region, donde caza de noche y descansa de dia entre los arbustos. Los vecinos lo ven seguido cerca de los caminos, sobre todo en invierno. Nadie sabe bien cuantos quedan, pero los guardaparques creen que son muchos.</p><p>Parrafo 6. El zorro gris vive en los montes y pastizales de la region, donde caza de noche y descansa de dia entre los arbustos. Los vecinos lo ven seguido cerca de los caminos, sobre todo en invierno. Nadie sabe bien cuantos quedan, pero los guardaparques creen que son muchos.</p><p>Parrafo 7. El zorro gris vive en los montes y pastizales de la region, donde caza de noche y descansa de dia entre los arbustos. Los vecinos lo ven seguido cerca de los caminos, sobre todo en invierno. Nadie sabe bien cuantos quedan, pero los guardaparques creen que son muchos.</p><p>Parrafo 8. El zorro gris vive en los montes y pastizales de la region, donde caza de noche y descansa de dia entre los arbustos. Los vecinos lo ven seguido cerca de los caminos, sobre todo en invierno. Nadie sabe bien cuantos quedan, pero los guardaparques creen que son muchos.</p><p onclick="document.title=\'mal\'">Con <a href="/dos">un enlace</a> y <b>formato</b>, para comprobar que el articulo conserva lo importante y descarta lo demas del sitio.</p></article><footer>Pie</footer></html>',
 '/pesada': '<title>Pesada</title><script>window.a=[];for(let i=0;i<60;i++){const b=new Uint8Array(1<<20);b.fill(i);a.push(b)};let n=0;setInterval(()=>{n++;const t=performance.now();while(performance.now()-t<20);},50)</script><h1>Pesada</h1>',
}
def crx(version, permisos):
    import hashlib, io, struct, zipfile
    b = io.BytesIO(); z = zipfile.ZipFile(b, 'w')
    z.writestr('manifest.json', json.dumps({'manifest_version': 3, 'name': 'Contadora', 'version': version, 'permissions': permisos,
        'content_scripts': [{'matches': ['http://localhost/*'], 'js': ['a.js']}]}))
    z.writestr('a.js', f'document.title += " ext{version}"'); z.close()
    clave = b'clave publica de prueba'; campo = lambda n, d: bytes([n << 3 & 127 | 2]) + bytes([len(d)]) + d
    firmado = bytes([0x82, 0xf1, 0x04, 18]) + campo(1, hashlib.sha256(clave).digest()[:16]) # campo 10000
    cab = campo(2, campo(1, clave)) + firmado
    return b'Cr24' + struct.pack('<II', 3, len(cab)) + cab + b.getvalue()
PEDIDOS = [] # en orden, lo que pidió el navegador de /enlaces y /lento
class H(http.server.BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'
    def log_message(self, *a): pass
    def texto(self, b):
        self.send_response(200); self.send_header('Content-Type', 'text/plain'); self.send_header('Content-Length', str(len(b))); self.end_headers(); self.wfile.write(b)
    def do_POST(self):
        self.rfile.read(int(self.headers.get('Content-Length', 0))); self.do_GET()
    def do_GET(self):
        p = self.path.split('?')[0]
        if p == '/tienda': # Chrome Web Store de mentira: publica la 1.0 y tiene la 2.0
            if 'updatecheck' not in self.path: return self.texto(crx('1.0', []))
            return self.texto(b'<gupdate><app><updatecheck codebase="http://localhost:8123/nueva.crx" version="2.0" status="ok"/></app></gupdate>')
        if p == '/nueva.crx': return self.texto(crx('2.0', []))
        if p == '/w/api.php': # Wikipedia de mentira
            t = 'Cerro Azul'
            return self.texto(json.dumps({'query': {'search': [{'title': t}], 'pages': [{'title': t, 'extract': 'El cerro Azul es una montaña. Su cumbre está a 2345 metros sobre el nivel del mar.'}]}}).encode())
        if p == '/a-google':
            self.send_response(302); self.send_header('Location', 'https://accounts.google.com/agente'); self.send_header('Content-Length', '0'); self.end_headers(); return
        if p == '/agente': # qué identificación llegó por red y cuál ve JavaScript
            red = 'real' if 'QtWebEngine' in self.headers.get('User-Agent', '') else 'chrome'
            b = f'<title>-</title><script>document.title="red:{red} js:"+(navigator.userAgent.includes("QtWebEngine")?"real":"chrome")</script>'.encode()
            self.send_response(200); self.send_header('Content-Type', 'text/html'); self.send_header('Content-Length', str(len(b))); self.end_headers(); self.wfile.write(b); return
        if p == '/pedidos': return self.texto(json.dumps(PEDIDOS).encode())
        if p == '/enlaces' or p.startswith('/lento/'):
            PEDIDOS.append(self.path)
            if p == '/enlaces':
                filas = ['/lento/a', '/lento/b', '/lento/salir', '/lento/c?borrar=1', 'http://127.0.0.1:8123/lento/otro', '/lento/d']
                b = ('<title>Enlaces</title><body style="margin:0">' + ''.join(f'<a href="{h}" style="display:block;height:60px">{h}</a>' for h in filas)).encode()
            else: time.sleep(.7); b = f'<title>Lenta {p[7:]}</title>{p}'.encode()
            self.send_response(200); self.send_header('Content-Type', 'text/html'); self.send_header('Content-Length', str(len(b)))
            if 'estricta' in self.path: self.send_header('Content-Security-Policy', "script-src 'self'")
            if p != '/enlaces': self.send_header('Cache-Control', 'max-age=60' if p.endswith('/d') else 'no-store')
            self.end_headers(); self.wfile.write(b); return
        if p == '/filtros/anuncios.txt':
            return self.texto(b'! lista de prueba\n||avisos.prueba^\n/publi/aviso.$script,xmlhttprequest\n##.ad-banner\nlocalhost##.propio-aviso\n')
        if p.startswith('/filtros/'): return self.texto(b'! vacia\n')
        if p == '/amenazas': return self.texto(b'||peligro.prueba^\n||malo.prueba^\n')
        if p == '/programa.sh':
            b = b'#!/bin/sh\n'; self.send_response(200); self.send_header('Content-Type', 'application/x-sh'); self.send_header('Content-Disposition', 'attachment'); self.send_header('Content-Length', str(len(b))); self.end_headers(); self.wfile.write(b); return
        if p == '/lenta':
            n = 4_000_000; self.send_response(200); self.send_header('Content-Type', 'application/octet-stream')
            self.send_header('Content-Disposition', 'attachment; filename="lenta.bin"'); self.send_header('Content-Length', str(n)); self.end_headers()
            try:
                for _ in range(40): self.wfile.write(b'x' * (n // 40)); time.sleep(.12)
            except Exception: pass
            return
        if p == '/archivo':
            b = b'hola\n' * 100; self.send_response(200); self.send_header('Content-Type', 'application/octet-stream')
            self.send_header('Content-Disposition', 'attachment; filename="informe final.txt"')
        elif p == '/clave' and self.headers.get('Authorization') != 'Basic ' + base64.b64encode(b'ana:123').decode():
            b = b''; self.send_response(401); self.send_header('WWW-Authenticate', 'Basic realm="zona"')
        elif p == '/clave': b = b'<title>Adentro</title>'; self.send_response(200); self.send_header('Content-Type', 'text/html; charset=utf-8')
        elif p == '/cookie':
            c = self.headers.get('Cookie', ''); b = f'<title>c:{c}</title>'.encode(); self.send_response(200); self.send_header('Content-Type', 'text/html; charset=utf-8'); self.send_header('Set-Cookie', 'v=1; Max-Age=99999')
        elif p == '/muestra.mp4':
            b = open(__file__.rsplit('/', 1)[0] + '/muestra.mp4', 'rb').read(); self.send_response(200); self.send_header('Content-Type', 'video/mp4')
        elif p in P or p.startswith('/n/'):
            b = P.get(p, f'<title>Sitio {p[3:]}</title><h1>{p}</h1>' + '<p>texto</p>' * 200).encode(); self.send_response(200); self.send_header('Content-Type', 'text/html; charset=utf-8')
        else: b = b'<title>404</title>'; self.send_response(404); self.send_header('Content-Type', 'text/html')
        self.send_header('Content-Length', str(len(b))); self.end_headers(); self.wfile.write(b)
if len(sys.argv) > 3: # certificado y clave: la misma web por HTTPS en 8443, para hacer de accounts.google.com
    tls = http.server.ThreadingHTTPServer(('127.0.0.1', 8443), H); c = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER); c.load_cert_chain(sys.argv[2], sys.argv[3])
    tls.socket = c.wrap_socket(tls.socket, server_side=True); threading.Thread(target=tls.serve_forever, daemon=True).start()
http.server.ThreadingHTTPServer(('0.0.0.0', int(sys.argv[1]) if len(sys.argv) > 1 else 8123), H).serve_forever()
