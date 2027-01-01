// Corre en una página sin ventana, en su propio proceso. Habla con Translator.cpp por la consola.
const tell = m => console.log('bandyt:' + JSON.stringify(m));
const worker = new Worker('translator-worker.js');
const waiting = new Map();
let last = 0;
worker.onmessage = ({ data }) => {
    const [ok, fail] = waiting.get(data.id);
    waiting.delete(data.id);
    data.error ? fail(new Error(data.error.message)) : ok(data.result);
};
worker.onerror = e => tell({ type: 'broken', error: e.message });
const call = (name, args, transfer) => new Promise((ok, fail) => {
    waiting.set(++last, [ok, fail]);
    worker.postMessage({ id: last, name, args }, transfer || []);
});

const loaded = new Map();
async function file(pair, name, hash) {
    const r = await fetch(`/modelos/${pair}/${name}`);
    if (!r.ok) throw new Error('falta ' + name);
    const data = await new Response(r.body.pipeThrough(new DecompressionStream('gzip'))).arrayBuffer();
    if (hash) {
        const sum = [...new Uint8Array(await crypto.subtle.digest('SHA-256', data))].map(b => b.toString(16).padStart(2, '0')).join('');
        if (sum !== hash) { tell({ type: 'damaged', pair }); throw new Error('el modelo no coincide con el original'); }
    }
    return data;
}
function load({ pair, from, to, hash, split }) {
    if (!loaded.has(pair)) loaded.set(pair, (async () => {
        const model = await file(pair, 'model', hash), shortlist = await file(pair, 'lexicalShortlist');
        const vocabs = split ? [await file(pair, 'srcVocab'), await file(pair, 'trgVocab')] : [await file(pair, 'vocab')];
        await call('loadTranslationModel', [{ from, to }, { model, shortlist, vocabs }], [model, shortlist, ...vocabs]); // se ceden, sin copiarlos
    })());
    return loaded.get(pair);
}
const ready = call('initialize', [{ cacheSize: 0 }]);
async function ask({ id, models, texts }) {
    try {
        await ready;
        for (const m of models) await load(m);
        const out = await call('translate', [{ models: models.map(({ from, to }) => ({ from, to })), texts: texts.map(text => ({ text, html: true })) }]);
        tell({ type: 'done', id, texts: out.map(r => r.target.text) });
    } catch (e) {
        models.forEach(m => loaded.delete(m.pair));
        tell({ type: 'failed', id, error: String(e.message || e) });
    }
}
tell({ type: 'ready' });
