// Corre en un mundo aislado: la página no ve estas variables ni el canal.
(() => {
    if (globalThis.__bandytFill) return;
    const call = (method, ...args) => {
        try { qt.webChannelTransport.send(JSON.stringify({ type: 6, id: 1, object: 'bandyt', method, args })); } catch (e) { /* sin canal */ }
    };
    const shown = e => e.offsetParent !== null && !e.disabled;
    const secrets = root => [...(root || document).querySelectorAll('input[type=password]')].filter(shown);
    // El usuario es el último campo de texto antes de la contraseña.
    const userField = pass => {
        const all = [...(pass.form || document).querySelectorAll('input')];
        return all.slice(0, all.indexOf(pass)).reverse()
            .find(e => ['text', 'email', 'tel', ''].includes(e.getAttribute('type') || '') && shown(e)) || null;
    };
    let last = '';
    const capture = root => {
        const list = secrets(root).filter(e => e.value);
        if (!list.length) return;
        // Al cambiar la clave: vieja, nueva, repetir nueva. Interesa la repetida.
        const n = list.length;
        const pass = n > 1 && list[n - 1].value === list[n - 2].value ? list[n - 2] : list[0];
        const user = userField(list[0]);
        const key = JSON.stringify([user && user.value, pass.value]);
        if (key === last) return;
        last = key;
        call('submitted', location.origin, user ? user.value.trim() : '', pass.value);
    };
    addEventListener('submit', e => capture(e.target), true);
    addEventListener('keydown', e => { if (e.key === 'Enter' && e.target.type === 'password') capture(e.target.form); }, true);
    addEventListener('click', e => {
        const b = e.target.closest && e.target.closest('button,input[type=submit],[role=button]');
        if (b && secrets().some(p => p.value)) capture(b.form);
    }, true);

    let seen = false;
    const look = () => { if (!seen && secrets().length) { seen = true; call('formSeen', location.origin); } };
    addEventListener('focusin', look, true); // formularios que aparecen más tarde
    look();
    addEventListener('load', look);

    const put = (field, value) => {
        Object.getOwnPropertyDescriptor(HTMLInputElement.prototype, 'value').set.call(field, value);
        field.dispatchEvent(new Event('input', { bubbles: true }));
        field.dispatchEvent(new Event('change', { bubbles: true }));
    };
    globalThis.__bandytFill = (origin, user, password) => {
        if (origin !== location.origin) return;
        const pass = secrets()[0];
        if (!pass) return;
        const name = userField(pass);
        if (name && !name.readOnly) put(name, user);
        put(pass, password);
        last = JSON.stringify([name && name.value, password]);
    };
})();
