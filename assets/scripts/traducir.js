// Traduce la página en su lugar. Trabaja por bloques, con el formato incluido, y solo lo que
// está cerca de verse: el resto se traduce al llegar. No cambia estilos ni eventos.
(() => {
    if (globalThis.__bandytTr) return;
    const SKIP = 'script,style,noscript,template,textarea,pre,code,kbd,samp,svg,math,canvas,video,audio,object,iframe,[translate=no],.notranslate,[contenteditable=""],[contenteditable=true],select';
    const INLINE = new Set('A ABBR ACRONYM B BDI BDO BIG CITE DEL DFN EM FONT I INS LABEL MARK Q S SMALL SPAN STRIKE STRONG SUB SUP TIME TT U VAR WBR BR IMG'.split(' '));
    const VOID = new Set(['BR', 'IMG', 'WBR']);
    const letters = /\p{L}{2}/u;
    let on = false, token = 0, ids = 0;
    const blocks = new Map();      // id -> bloque pedido
    const own = new WeakMap();     // nodo de texto -> texto que pusimos
    const undo = [];               // cómo volver atrás, en orden
    let queue = [], queued = new WeakSet(), busy = 0, sentAny = false, missing = 0;

    const esc = s => s.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;');
    const inline = n => n.nodeType === 3 || n.nodeType === 8 || (n.nodeType === 1 && INLINE.has(n.tagName) && !n.matches(SKIP) && [...n.childNodes].every(inline));
    const hasText = n => letters.test(n.textContent) && !(n.nodeType === 3 && own.get(n) === n.data);

    // Parte el árbol en tramos de nodos en línea seguidos: cada uno es una frase o un párrafo.
    const collect = (root, out) => {
        if (root.nodeType !== 1 || root.matches(SKIP) || root.isContentEditable) return;
        let run = [];
        const close = () => { if (run.some(hasText)) out.push({ parent: root, nodes: run }); run = []; };
        for (const n of root.childNodes) {
            if (n.nodeType === 8) continue;
            if (inline(n)) run.push(n);
            else { close(); collect(n, out); }
        }
        close();
        if (root.shadowRoot) for (const c of root.shadowRoot.children) collect(c, out);
    };

    const serialize = (nodes, elements) => nodes.map(n => {
        if (n.nodeType === 3) return esc(n.data.replace(/\s+/g, ' '));
        if (n.nodeType !== 1) return '';
        const i = elements.push(n) - 1;
        return VOID.has(n.tagName) ? `<img id="${i}">` : `<span id="${i}">${serialize([...n.childNodes], elements)}</span>`;
    }).join('');

    const shape = nodes => nodes.map(n => n.nodeType === 3 ? (n.data.trim() ? 't' : '') : n.nodeType === 1 ? `(${shape([...n.childNodes])})` : '').join('');
    const texts = (nodes, out) => { for (const n of nodes) n.nodeType === 3 ? n.data.trim() && out.push(n) : n.nodeType === 1 && texts([...n.childNodes], out); return out; };
    const order = nodes => nodes.flatMap(n => n.nodeType === 1 ? [n.id, ...order([...n.childNodes])] : []);

    const setText = (node, value) => {
        undo.push([node, node.data, value]);
        own.set(node, value);
        node.data = value;
    };
    const apply = (b, html) => {
        const live = b.nodes.filter(n => n.parentNode === b.parent);
        if (live.length !== b.nodes.length) return; // la página lo cambió mientras tanto
        const box = new DOMParser().parseFromString(html, 'text/html').body;
        const fresh = [...box.childNodes];
        const was = texts(b.nodes, []), now = texts(fresh, []);
        const same = was.length === now.length && shape(b.nodes) === shape(fresh) && order(fresh).every((id, i) => Number(id) === i);
        if (same) { // mismo orden: se cambia solo el texto, sin mover nada
            was.forEach((n, i) => {
                setText(n, n.data.match(/^\s*/)[0] + now[i].data.trim() + n.data.match(/\s*$/)[0]);
            });
            return;
        }
        const used = new Set();
        const build = n => {
            if (n.nodeType === 3) { const t = document.createTextNode(n.data); own.set(t, n.data); return t; }
            const original = b.elements[Number(n.id)];
            if (!original) return document.createTextNode(n.textContent);
            const e = used.has(original) ? original.cloneNode(false) : original;
            used.add(original);
            if (VOID.has(original.tagName)) return e;
            const before = [...e.childNodes], kids = [...n.childNodes].map(build);
            if (e === original) undo.push([e, before]);
            e.replaceChildren(...kids);
            return e;
        };
        const edge = [b.nodes[0], b.nodes[b.nodes.length - 1]].map((n, i) => n.nodeType === 3 && (i ? /\s$/ : /^\s/).test(n.data));
        undo.push([b.parent, [...b.parent.childNodes]]);
        const mark = document.createComment('');
        b.parent.insertBefore(mark, b.nodes[0]);
        const built = fresh.map(build);
        // Lo que el traductor haya perdido (una imagen, un salto) queda al final.
        for (const e of b.elements) if (!used.has(e) && !built.some(x => x.contains(e)) && VOID.has(e.tagName)) built.push(e);
        b.nodes.forEach(n => { if (n.parentNode === b.parent) n.remove(); });
        mark.replaceWith(...(edge[0] ? [' '] : []), ...built, ...(edge[1] ? [' '] : []));
    };

    const pump = () => {
        while (on && queue.length && busy < 2) {
            const batch = [];
            let size = 0;
            while (queue.length && batch.length < 24 && size < 2500) {
                const b = queue.shift();
                if (!b.node && !b.nodes.every(n => n.isConnected)) continue;
                b.elements = [];
                b.html = b.node ? esc(b.get()) : serialize(b.nodes, b.elements);
                if (!b.html.trim()) continue;
                size += b.html.length;
                const id = ++ids;
                blocks.set(id, b);
                batch.push([id, b.html]);
            }
            if (!batch.length) break;
            busy++;
            sentAny = true;
            __bandytPage.call('translate', [token, batch.map(x => x[0]), batch.map(x => x[1].trim())]);
        }
        __bandytPage.call('translated', [token, busy === 0 && queue.length === 0]);
    };
    let soon = 0;
    const push = list => { queue.push(...list); if (!soon) soon = setTimeout(() => { soon = 0; pump(); }, 30); };

    // Cada tramo espera a que su elemento esté a menos de una pantalla de distancia.
    const near = new Map();
    const sight = new IntersectionObserver(entries => {
        const ready = [];
        for (const e of entries) if (e.isIntersecting) {
            sight.unobserve(e.target);
            const list = near.get(e.target) || [];
            near.delete(e.target);
            ready.push([e.boundingClientRect.top, list]);
        }
        const score = t => t < 0 ? 1e6 - t : t;
        ready.sort((a, b) => score(a[0]) - score(b[0]));
        if (on && ready.length) push(ready.flatMap(r => r[1]));
    }, { rootMargin: '100% 0px' });
    const add = root => {
        const out = [];
        collect(root, out);
        for (const b of out) {
            if (b.nodes.every(n => queued.has(n))) continue;
            b.nodes.forEach(n => queued.add(n));
            if (!near.has(b.parent)) near.set(b.parent, []);
            near.get(b.parent).push(b);
            sight.observe(b.parent);
        }
    };
    const extras = () => {
        const list = [];
        const title = document.querySelector('title');
        if (title && letters.test(title.textContent)) list.push({ node: title, get: () => title.textContent, set: v => { title.textContent = v; } });
        for (const e of document.querySelectorAll('input[placeholder],textarea[placeholder]'))
            if (letters.test(e.placeholder)) list.push({ node: e, get: () => e.placeholder, set: v => { e.placeholder = v; } });
        for (const e of document.querySelectorAll('input[type=submit],input[type=button]'))
            if (letters.test(e.value)) list.push({ node: e, get: () => e.value, set: v => { e.value = v; } });
        return list;
    };

    let changed = new Set(), timer = 0;
    const watcher = new MutationObserver(list => {
        for (const m of list) {
            if (m.type === 'characterData') { if (own.get(m.target) !== m.target.data) { queued.delete(m.target); if (m.target.parentElement) changed.add(m.target.parentElement); } }
            else for (const n of m.addedNodes) {
                if (n.nodeType === 1) changed.add(n);
                else if (n.nodeType === 3 && own.get(n) !== n.data && n.parentElement) changed.add(n.parentElement);
            }
        }
        if (changed.size && !timer) timer = setTimeout(() => {
            timer = 0;
            const roots = changed;
            changed = new Set();
            for (const r of roots) if (on && r.isConnected) add(r.closest(SKIP) ? document.createElement('i') : r);
        }, 300);
    });

    globalThis.__bandytTr = {
        start(t) {
            if (on) return;
            on = true; token = t; missing = 0;
            push(extras());
            if (document.body) add(document.body);
            const reader = document.querySelector('bandyt-lectura'); // en modo lectura, lo que se ve es esto
            if (reader) add(reader);
            watcher.observe(document.documentElement, { childList: true, subtree: true, characterData: true });
            pump();
        },
        put(t, list, out) {
            if (t !== token || !on) return;
            busy--;
            if (out) list.forEach((id, i) => {
                const b = blocks.get(id);
                blocks.delete(id);
                if (!b || !out[i]) return;
                if (b.node) {
                    const before = b.get(), value = new DOMParser().parseFromString(out[i], 'text/html').body.textContent;
                    b.set(value);
                    undo.push([() => { if (b.get() === value) b.set(before); }]);
                } else try { apply(b, out[i]); } catch (e) { missing++; }
            });
            watcher.takeRecords().forEach(() => {}); // los cambios propios no se vuelven a mirar
            pump();
        },
        restore() {
            on = false;
            watcher.disconnect();
            sight.disconnect();
            near.clear(); blocks.clear();
            queue = []; busy = 0; queued = new WeakSet();
            for (const [what, before, value] of undo.reverse()) {
                if (typeof what === 'function') what();
                else if (what.nodeType === 3) { if (what.data === value) what.data = before; own.delete(what); }
                else if (what.isConnected || what.parentNode) what.replaceChildren(...before);
            }
            undo.length = 0;
        }
    };
})();
