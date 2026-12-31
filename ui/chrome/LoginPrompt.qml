import QtQuick
import Bandyt.Core
import Bandyt.Ui

Rectangle {
    id: prompt
    required property var browser
    property var surface
    readonly property var login: surface ? surface.submitted : null
    visible: login !== null && login !== undefined
    width: 344
    height: column.implicitHeight + 30
    radius: Theme.radiusL
    color: Theme.raised
    border.color: Theme.line
    Accessible.role: Accessible.AlertMessage
    Accessible.name: title.text
    onLoginChanged: if (login) user.text = login.user
    function dismiss() { surface.candidate = null }
    MouseArea { anchors.fill: parent; hoverEnabled: true }
    Column {
        id: column
        x: 16; y: 15; width: parent.width - 32
        spacing: 12
        Row {
            spacing: 11
            Icon { name: "key"; size: 22; color: Theme.accentInk }
            Label { id: title; width: 272; wrapMode: Text.Wrap; maximumLineCount: 3; lineHeight: 1.2
                text: !prompt.login ? "" : (prompt.login.kind === "changed" ? "¿Actualizar la contraseña de " : "¿Guardar la contraseña de ") + prompt.login.origin.replace(/^https?:\/\/(www\.)?/, "") + "?" }
        }
        Field { id: user; width: parent.width; placeholderText: "Usuario"; readOnly: !!prompt.login && prompt.login.kind === "changed" }
        Row {
            anchors.right: parent.right; spacing: 8
            PushButton { visible: !!prompt.login && prompt.login.kind === "new"; text: "Nunca acá"; onClicked: { Vault.neverFor(prompt.login.origin); prompt.dismiss() } }
            PushButton { text: "Ahora no"; onClicked: prompt.dismiss() }
            PushButton { primary: true; text: prompt.login && prompt.login.kind === "changed" ? "Actualizar" : "Guardar"
                onClicked: {
                    const site = prompt.login.origin, name = user.text.trim(), secret = prompt.login.password, browser = prompt.browser
                    const save = () => browser.toast(Vault.save(site, name, secret) ? "Contraseña guardada" : Vault.error || "No se pudo guardar la contraseña")
                    Vault.unlock() || !Vault.master ? save() : browser.dialogs.master(save)
                    prompt.dismiss()
                } }
        }
    }
}
