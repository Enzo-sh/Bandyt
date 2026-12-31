pragma Singleton
import QtQml

QtObject {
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
