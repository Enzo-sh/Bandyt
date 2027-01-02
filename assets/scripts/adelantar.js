// Corre en un mundo aislado. Cuando el puntero se detiene sobre un enlace del mismo sitio, pide esa
// página: al hacer clic ya llegó, o está en camino. A otros sitios no les avisa nada hasta que se aprieta.
(() => {
    if (globalThis.__bandytAhead || !/^https?:$/.test(location.protocol)) return;
    globalThis.__bandytAhead = true;
    const REST = 65, MOST = 12; // ms de puntero quieto; enlaces por página
    // Un enlace que hace algo no se pide sin que lo toquen.
    const acts = /(^|[\/._-])(log-?out|sign-?out|log-?off|salir|cerrar-?sesion|delete|remove|borrar|eliminar|quitar|add|agregar|cart|carrito|buy|comprar|checkout|unsubscribe|desuscribir|baja|download|descargar|confirm|confirmar|vote|votar|like|follow|seguir|accept|aceptar|cancel|cancelar|toggle|edit|editar|new|print|export)([\/._-]|$)/i;
    const files = /\.(zip|rar|7z|gz|xz|bz2|tar|tgz|deb|rpm|exe|msi|dmg|iso|apk|appimage|pdf|mp[34]|m4[av]|mkv|webm|avi|mov|flac|wav|ogg|docx?|xlsx?|pptx?|odt|ods|csv)$/i;
    const asked = new Set();
    const here = () => location.href.split('#')[0];
    const link = e => { const a = e.target.closest && e.target.closest('a[href]'); return a && typeof a.href === 'string' ? a : null; };
    const put = (rel, href, as) => {
        const l = document.createElement('link');
        l.rel = rel; l.href = href; if (as) l.as = as;
        const gone = () => l.remove();
        l.onload = l.onerror = gone;
        if (rel === 'preconnect') setTimeout(gone, 3000);
        (document.head || document.documentElement).appendChild(l);
    };
    // Con reglas de especulación el motor guarda la respuesta y la usa al hacer clic, aunque el sitio pida
    // no guardarla en caché. Si la política del sitio no las deja, queda el pedido común.
    let barred = !HTMLScriptElement.supports || !HTMLScriptElement.supports('speculationrules');
    const ahead = href => {
        if (!barred) {
            const s = document.createElement('script');
            const no = e => { if (/^script-src/.test(e.effectiveDirective)) { barred = true; put('prefetch', href, 'document'); } };
            document.addEventListener('securitypolicyviolation', no);
            setTimeout(() => document.removeEventListener('securitypolicyviolation', no), 500);
            try {
                s.type = 'speculationrules';
                s.textContent = JSON.stringify({ prefetch: [{ source: 'list', urls: [href], eagerness: 'immediate' }] });
                (document.head || document.documentElement).appendChild(s);
                return;
            } catch (e) { barred = true; }
        }
        put('prefetch', href, 'document');
    };
    const fit = a => {
        let u;
        try { u = new URL(a.href); } catch (e) { return ''; }
        if (u.origin !== location.origin || u.search || a.hasAttribute('download') || a.dataset.method || /nofollow/.test(a.rel) || a.hasAttribute('onclick') || a.getAttribute('role') === 'button') return '';
        let path = u.pathname;
        try { path = decodeURIComponent(path); } catch (e) { /* mal escrita: se compara como está */ }
        u.hash = '';
        return acts.test(path) || files.test(path) || u.href === here() || asked.has(u.href) ? '' : u.href;
    };
    let timer = 0, over = null;
    const stop = () => { clearTimeout(timer); over = null; };
    document.addEventListener('mouseover', e => {
        if (!e.isTrusted) return;
        const a = link(e);
        if (a === over) return;
        stop();
        if (!a || asked.size >= MOST || (navigator.connection && navigator.connection.saveData)) return;
        const href = fit(a);
        if (!href) return;
        over = a;
        timer = setTimeout(() => { asked.add(href); ahead(href); }, REST);
    }, { passive: true, capture: true });
    addEventListener('mousedown', e => {
        if (!e.isTrusted || e.button > 1) return;
        const a = link(e);
        if (a && /^https?:$/.test(a.protocol) && a.origin !== location.origin) put('preconnect', a.origin);
    }, { passive: true, capture: true });
})();
