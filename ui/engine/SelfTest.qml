import QtQuick
import QtQuick.Window
import QtWebEngine

// Comprobación del motor para instalaciones y actualizaciones.
Window {
    id: test
    width: 320; height: 240
    visible: true
    function finish(code) { Qt.exit(code) }
    WebEngineProfile { id: memory; offTheRecord: true }
    WebEngineView {
        anchors.fill: parent
        profile: memory
        onRenderProcessTerminated: { console.log("La página de prueba se cerró"); test.finish(3) }
        onTitleChanged: if (title.startsWith("listo")) { console.log("Motor en orden: " + title); test.finish(0) }
        Component.onCompleted: loadHtml("<canvas id=c width=20 height=20></canvas><script>const x=c.getContext('2d');x.fillRect(0,0,9,9);" +
            "const v=document.createElement('video');Promise.resolve(x.getImageData(1,1,1,1).data[3]).then(a=>{" +
            "document.title=(a===255?'listo':'mal')+' h264:'+(v.canPlayType('video/mp4;codecs=avc1.42E01E')||'no')+' aac:'+(v.canPlayType('audio/mp4;codecs=mp4a.40.2')||'no')})</script>")
    }
    Timer { interval: 60000; running: true; onTriggered: { console.log("El motor no respondió"); test.finish(4) } }
}
