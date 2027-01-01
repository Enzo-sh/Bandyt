// Modo lectura. Extrae el artículo con Readability (Mozilla, licencia Apache 2.0) y lo muestra
// sobre la página, que queda intacta debajo. Los controles están afuera, en la interfaz:
// la página no recibe ni manda nada.
(() => {
    if (globalThis.__bandytLectura) return;
    let host = null, root = null, hidden = null, look = null, pieces = [], lang = '';
    const COLORS = {
        claro: ['#fbfcfe', '#1d2130', '#5b6378', '#1a5fd0', '#e6eaf2', '#ffe08a'],
        sepia: ['#f6eddc', '#3b2f20', '#7a6a54', '#9a4f13', '#e9dcc4', '#f3c56b'],
        oscuro: ['#11131d', '#dfe3ee', '#949bb0', '#7fb0ff', '#1e2231', '#365a9c']
    };
    const css = s => {
        const [back, ink, soft, link, block, mark] = COLORS[s.tone] || COLORS.claro;
        const font = s.font === 'serif' ? 'Georgia, "Noto Serif", "DejaVu Serif", serif' : 'system-ui, "Noto Sans", "DejaVu Sans", sans-serif';
        return `:host{all:initial;position:fixed;inset:0;z-index:2147483647;overflow:auto;background:${back};color:${ink};font:${s.size}px/1.65 ${font};color-scheme:${s.tone === 'oscuro' ? 'dark' : 'light'}}
.hoja{max-width:${s.width}px;margin:0 auto;padding:56px 22px 140px;overflow-wrap:break-word}
h1{font-size:1.85em;line-height:1.2;margin:0 0 .35em;text-wrap:balance}h2{font-size:1.4em;line-height:1.3;margin:1.7em 0 .5em}h3,h4,h5,h6{font-size:1.15em;margin:1.5em 0 .4em}
.datos{color:${soft};font-size:.82em;margin:0 0 2.2em;padding-bottom:1.3em;border-bottom:1px solid ${block}}
p,ul,ol,blockquote,figure,pre,table{margin:0 0 1.15em}a{color:${link};text-underline-offset:.15em}img,video,picture{max-width:100%;height:auto;border-radius:8px}
figure{margin-inline:0}figcaption{color:${soft};font-size:.82em;margin-top:.5em}blockquote{border-left:3px solid ${link};margin-left:0;padding-left:1.1em;color:${soft}}
pre{background:${block};padding:1em;border-radius:8px;overflow:auto;font-size:.85em;line-height:1.5}code{font-family:ui-monospace,monospace}
table{border-collapse:collapse;display:block;overflow:auto;font-size:.9em}td,th{border:1px solid ${block};padding:.45em .7em;text-align:left}hr{border:0;border-top:1px solid ${block};margin:2em 0}
::highlight(bandyt-voz){background:${mark};color:${s.tone === 'oscuro' ? '#fff' : ink}}::selection{background:${mark}}`;
    };
    const clean = html => {
        const box = new DOMParser().parseFromString(html, 'text/html').body;
        box.querySelectorAll('script,style,link,meta,noscript,iframe,object,embed,form,input,button,select,textarea,svg').forEach(e => e.remove());
        for (const e of box.querySelectorAll('*')) for (const a of [...e.attributes])
            if (!['href', 'src', 'srcset', 'sizes', 'alt', 'title', 'colspan', 'rowspan', 'lang', 'dir', 'datetime', 'controls', 'poster', 'start'].includes(a.name)
                || (/^(href|src|poster)$/.test(a.name) && /^\s*(javascript|data:text|vbscript)/i.test(a.value))) e.removeAttribute(a.name);
        box.querySelectorAll('video').forEach(v => { v.controls = true; });
        return box;
    };
    const unmark = () => { if (CSS.highlights) CSS.highlights.delete('bandyt-voz'); };
    globalThis.__bandytLectura = {
        abrir(style) {
            if (host) return null;
            const a = new Readability(document.cloneNode(true), { charThreshold: 250 }).parse();
            if (!a || !a.content || (a.textContent || '').trim().length < 200) return null;
            lang = (a.lang || document.documentElement.lang || '').slice(0, 2).toLowerCase();
            host = document.createElement('bandyt-lectura');
            root = host.attachShadow({ mode: 'open' });
            look = new CSSStyleSheet();
            look.replaceSync(css(style));
            root.adoptedStyleSheets = [look];
            const article = document.createElement('article');
            article.className = 'hoja';
            if (lang) article.lang = lang;
            const words = a.textContent.trim().split(/\s+/).length, minutes = Math.max(1, Math.round(words / 220));
            const h = document.createElement('h1');
            // El título de la pestaña suele traer el nombre del sitio; el de la nota, no.
            const own = [...document.querySelectorAll('h1')].map(x => x.textContent.trim()).find(x => x.length > 4 && (a.title || '').startsWith(x));
            h.textContent = own || a.title || document.title;
            const d = document.createElement('p');
            d.className = 'datos';
            d.textContent = [a.byline, a.siteName || location.hostname.replace(/^www\./, ''), minutes + ' min de lectura'].filter(Boolean).join(' · ');
            const body = clean(a.content), first = body.querySelector('h1,h2');
            if (first && first.textContent.trim() === h.textContent.trim()) first.remove();
            article.append(h, d, ...body.childNodes);
            root.append(article);
            // La página deja de dibujarse mientras tanto.
            hidden = new CSSStyleSheet();
            hidden.replaceSync('body{display:none!important}html{overflow:hidden!important}');
            document.adoptedStyleSheets = [...document.adoptedStyleSheets, hidden];
            document.documentElement.append(host);
            host.tabIndex = -1;
            host.focus({ preventScroll: true });
            return { title: h.textContent, minutes, lang };
        },
        estilo(style) { if (look) look.replaceSync(css(style)); },
        // Las frases del artículo, para la voz. Empieza por la primera que se ve.
        frases() {
            pieces = [];
            if (!root) return null;
            const split = globalThis.Intl && Intl.Segmenter ? new Intl.Segmenter(lang || undefined, { granularity: 'sentence' }) : null;
            for (const b of root.querySelectorAll('h1,h2,h3,h4,h5,h6,p:not(.datos),li,figcaption,blockquote,td')) {
                if (b.querySelector('p,li,h1,h2,h3,h4,h5,h6,td')) continue;
                const nodes = [], walk = document.createTreeWalker(b, NodeFilter.SHOW_TEXT);
                let text = '';
                while (walk.nextNode()) { nodes.push([text.length, walk.currentNode]); text += walk.currentNode.data; }
                const at = i => { let n = nodes[0]; for (const x of nodes) if (x[0] <= i) n = x; return [n[1], Math.min(i - n[0], n[1].data.length)]; };
                for (const s of split ? split.segment(text) : [{ segment: text, index: 0 }]) {
                    if (!/[\p{L}\p{N}]/u.test(s.segment)) continue;
                    const r = document.createRange();
                    r.setStart(...at(s.index));
                    r.setEnd(...at(s.index + s.segment.trimEnd().length));
                    pieces.push([s.segment.replace(/\s+/g, ' ').trim().slice(0, 900), r]);
                }
            }
            const from = pieces.findIndex(p => p[1].getBoundingClientRect().bottom > 40);
            return { lang, from: Math.max(0, from), texts: pieces.map(p => p[0]) };
        },
        marcar(i) {
            unmark();
            const p = pieces[i];
            if (!p || !host) return;
            if (CSS.highlights && globalThis.Highlight) CSS.highlights.set('bandyt-voz', new Highlight(p[1]));
            const r = p[1].getBoundingClientRect();
            if (r.top < 60 || r.bottom > innerHeight - 120) host.scrollBy({ top: r.top - innerHeight * 0.3, behavior: 'smooth' });
        },
        cerrar() {
            unmark();
            if (!host) return;
            host.remove();
            document.adoptedStyleSheets = document.adoptedStyleSheets.filter(s => s !== hidden);
            host = root = look = hidden = null;
            pieces = [];
        }
    };
})();
