pragma Singleton
import QtQml

QtObject {
    // Selector corto y estable para el elemento que está en un punto. Nunca la página entera.
    readonly property string pick: "(() => { let e = document.elementFromPoint(X,Y); if (!e || /^(HTML|BODY|MAIN)$/.test(e.tagName)) return '';" +
            " const only = s => { try { return document.querySelectorAll(s).length === 1 } catch (x) { return false } };" +
            " const word = c => /^[A-Za-z_-][\\w-]{2,}$/.test(c) && !/\\d{4,}/.test(c);" +
            " for (let p = e; p.parentElement && !/^(BODY|MAIN)$/.test(p.parentElement.tagName); p = p.parentElement) {" +
            "  const a = p.getBoundingClientRect(), b = p.parentElement.getBoundingClientRect(); if (b.width * b.height > a.width * a.height * 1.3 + 400) break; e = p.parentElement; }" +
            " const path = []; for (let n = e; n && n.parentElement && path.length < 6; n = n.parentElement) {" +
            "  if (n.id && word(n.id)) { path.unshift('#' + n.id); break; }" +
            "  const c = [...n.classList].filter(word).slice(0, 2).map(x => '.' + x).join(''); let s = n.tagName.toLowerCase() + c;" +
            "  const twins = [...n.parentElement.children].filter(x => x.tagName === n.tagName && (!c || x.matches(s)));" +
            "  if (twins.length > 1) s = n.tagName.toLowerCase() + ':nth-of-type(' + ([...n.parentElement.children].filter(x => x.tagName === n.tagName).indexOf(n) + 1) + ')';" +
            "  path.unshift(s); if (only(path.join(' > '))) break; }" +
            " const r = path.join(' > '); return only(r) ? r : '' })()"

    // Texto para el índice del historial. Vacío si la página pide una contraseña o una tarjeta.
    readonly property string glean: "(() => { if (document.querySelector('input[type=password],input[autocomplete^=cc-]')) return '';" +
            " const m = document.querySelector('article, main, [role=main]'), t = m ? m.innerText : '';" +
            " return (t.length > 400 ? t : document.body ? document.body.innerText : '').slice(0, 40000) })()"

    // Títulos con enlace de una página de resultados, y el texto que los acompaña.
    readonly property string results: "(() => { const out = [], seen = new Set();" +
            " for (const h of document.querySelectorAll('h2, h3, a.result-title, .result-title')) {" +
            "  const a = h.closest('a[href]') || h.querySelector('a[href]'); if (!a || !/^https?:/.test(a.href) || !h.innerText.trim()) continue;" +
            "  if (a.hostname === location.hostname && !/\\/(url|ck|l)\\b/.test(a.pathname)) continue;" +
            "  if (seen.has(a.href)) continue; seen.add(a.href);" +
            "  let box = a, text = ''; for (let i = 0; i < 6 && box.parentElement; i++) { box = box.parentElement; const t = box.innerText || '';" +
            "   if (t.length > 1400) break; text = t; if (t.length > h.innerText.length + 90) break; }" +
            "  if (/^(ad|anuncio|patrocinado|sponsored)\\b/i.test(text)) continue;" +
            "  out.push({ title: h.innerText.trim(), url: a.href, text: text.replace(h.innerText, '').trim() }); if (out.length >= 9) break; }" +
            " return out })()"
}
