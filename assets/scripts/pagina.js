// Corre en un mundo aislado desde que empieza la página: oculta los anuncios que no se
// piden por red y avisa en qué idioma está. La página no ve estas variables ni el canal.
(() => {
    if (globalThis.__bandytPage) return;
    const waiting = new Map();
    let last = 100;
    const transport = () => globalThis.qt && qt.webChannelTransport;
    const call = (method, args, done) => {
        const t = transport();
        if (!t) return false;
        const id = ++last;
        if (done) waiting.set(id, done);
        t.onmessage = m => {
            const d = JSON.parse(m.data);
            if (d.type !== 10 || !waiting.has(d.id)) return;
            const f = waiting.get(d.id);
            waiting.delete(d.id);
            f(d.data);
        };
        t.send(JSON.stringify({ type: 6, id, object: 'bandyt', method, args }));
        return true;
    };
    const page = globalThis.__bandytPage = { call };
    if (!/^https?:$/.test(location.protocol)) return;

    // ---- Anuncios ----
    let sheet = null;
    const hide = list => {
        if (!list || !list.length) return;
        if (!sheet) {
            sheet = new CSSStyleSheet();
            document.adoptedStyleSheets = [...document.adoptedStyleSheets, sheet];
        }
        for (const s of list)
            try { sheet.insertRule(s + '{display:none!important}', sheet.cssRules.length); } catch (e) { /* selector que el motor no entiende */ }
    };
    page.hide = hide;
    const seen = new Set(), frames = new WeakSet();
    const names = root => {
        const out = [];
        const add = n => { if (!seen.has(n)) { seen.add(n); out.push(n); } };
        const one = e => { if (e.id) add('#' + e.id); for (const c of e.classList) add('.' + c); };
        if (root.classList) one(root);
        for (const e of root.querySelectorAll('[id],[class]')) one(e);
        return out;
    };
    const holes = () => {
        const list = [...document.querySelectorAll('iframe[src]')].filter(f => !frames.has(f) && /^https?:/.test(f.src));
        if (!list.length) return;
        list.forEach(f => frames.add(f));
        call('holes', [location.href, list.map(f => f.src)], r => list.forEach(f => { if (r.includes(f.src)) f.style.setProperty('display', 'none', 'important'); }));
    };
    // No se observa cada cambio ni se usa una lista viva: en una página que arma miles de elementos, el motor tendría que
    // anotarlos uno por uno. Se mira si la página cambió de tamaño, y recién ahí se la recorre.
    const watch = () => {
        let count = 0, last = new WeakRef(document), middle = last, timer = 0, since = performance.now();
        const look = () => {
            timer = 0;
            if (document.hidden) return; // sigue al volver a verse
            const all = document.querySelectorAll('*'), n = all.length, a = all[n - 1], b = all[n >> 1];
            let cost = 0;
            if (n !== count || a !== last.deref() || b !== middle.deref()) {
                count = n; last = new WeakRef(a); middle = new WeakRef(b); // sin retener lo que la página borre
                since = performance.now();
                const out = names(document.documentElement);
                if (out.length) call('hide', [location.href, out, false], hide);
                holes();
                cost = performance.now() - since;
            }
            // Una página que cambia se mira dos veces por segundo; una quieta, cada vez menos.
            const calm = performance.now() - since;
            timer = setTimeout(look, Math.max(calm < 5000 ? 500 : calm < 30000 ? 1500 : 4000, cost * 40));
        };
        const soon = () => { since = performance.now(); if (timer) clearTimeout(timer); timer = setTimeout(look, 250); };
        let scrolled = 0;
        addEventListener('scroll', () => { const t = performance.now(); if (t - scrolled > 1000) { scrolled = t; soon(); } }, { passive: true, capture: true });
        addEventListener('click', soon, { passive: true, capture: true });
        document.addEventListener('visibilitychange', () => { if (!document.hidden) soon(); });
        look();
    };
    const begin = () => {
        // Lo propio del sitio se pide ya; si hay algo que bloquear, recién ahí se mira la página.
        call('hide', [location.href, [], true], r => {
            hide(r);
            if (document.readyState === 'loading') addEventListener('DOMContentLoaded', watch, { once: true });
            else watch();
        });
    };
    transport() ? begin() : addEventListener('DOMContentLoaded', begin, { once: true });

    // ---- Idioma ----
    // Lo que declara la página a veces está mal: si el texto dice otra cosa, vale el texto.
    const common = {
        es: 'de la que el en los del las por con una para es se no al como más su pero sus le ya este sí porque esta entre cuando muy',
        en: 'the of and to in is that for it as was with be by on not he his but at are this have from or had an they which you',
        pt: 'de que não uma para com os em por mais as dos como mas ao ele das à seu sua ou quando muito nos já também só pelo até isso',
        fr: 'de la le et les des en un du une que est pour qui dans par plus pas au sur ne se ce il sont avec son aux mais comme ou',
        it: 'di che la il un a per è in una sono non si da come con anche più ma dei nel alla della le gli lo ha questo del',
        de: 'der die und in den von zu das mit sich des auf für ist im dem nicht ein eine als auch es an werden aus er hat dass sie nach',
        ca: 'de la el que i a les en els amb per un una és dels del no es al més com però seva aquest són ha va seu també',
        nl: 'de van het een en in is dat op te zijn met voor niet aan er om ook als dan maar bij uit nog naar heeft ze wordt door'
    };
    for (const k in common) common[k] = new Set(common[k].split(' '));
    const scripts = [['ja', /[\u3040-\u30ff]/g], ['ko', /[\uac00-\ud7af]/g], ['zh', /[\u4e00-\u9fff]/g], ['uk', /[іїєґ]/gi], ['ru', /[\u0400-\u04ff]/g], ['ar', /[\u0600-\u06ff]/g], ['el', /[\u0370-\u03ff]/g], ['he', /[\u0590-\u05ff]/g], ['hi', /[\u0900-\u097f]/g]];
    page.language = () => {
        const declared = (document.documentElement.lang || '').toLowerCase().split(/[-_]/)[0];
        let text = '';
        for (const e of document.querySelectorAll('p, h1, h2, h3, li, td')) {
            if (e.closest('pre, code, .notranslate, [translate=no]')) continue;
            text += ' ' + e.textContent;
            if (text.length > 4000) break;
        }
        if (text.length < 80) text += ' ' + (document.body ? document.body.textContent.slice(0, 4000) : '');
        for (const [lang, re] of scripts) {
            const n = (text.match(re) || []).length;
            if (n > text.length * (lang === 'ja' ? 0.05 : lang === 'uk' ? 0.02 : 0.25)) return lang === 'ru' && ['bg', 'sr', 'uk', 'mk', 'be'].includes(declared) ? declared : lang;
        }
        const words = text.toLowerCase().match(/[a-zà-ÿ]+/g) || [];
        let best = '', top = 0, second = 0;
        for (const k in common) {
            let n = 0;
            for (const w of words) if (common[k].has(w)) n++;
            if (n > top) { second = top; top = n; best = k; } else if (n > second) second = n;
        }
        return words.length > 25 && top / words.length > 0.18 && top > second * 1.25 ? best : declared;
    };
    // ¿Parece un artículo? Varios párrafos largos y visibles.
    page.article = () => {
        let score = 0;
        for (const p of document.querySelectorAll('p, pre')) {
            const n = p.textContent.trim().length;
            if (n < 140 || p.closest('li, footer, nav, aside, form') || !p.offsetParent) continue;
            score += Math.sqrt(n - 140);
            if (score > 20) return true;
        }
        return false;
    };
    const report = () => setTimeout(() => call('language', [location.href, page.language(), page.article()]), 300);
    document.readyState === 'complete' ? report() : addEventListener('load', report, { once: true });
})();
