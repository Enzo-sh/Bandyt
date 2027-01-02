#pragma once
#include <QString>
#include <QStringList>

// Qué abre Bandyt cuando lo pide el sistema, y cómo se vuelve el predeterminado.
// En Linux, la norma de freedesktop: mimeapps.list. En Windows solo se puede consultar: elige el usuario.
namespace DefaultApps
{
// web | pdf | images | media | mail
QStringList groups();
QStringList types(const QString &group);
// Todo lo que declara el acceso del menú: los grupos y algunos tipos más que también se abren.
QStringList allTypes();

// Texto de un mimeapps.list con "app" primero para esos tipos. Lo demás queda como estaba.
QString assigned(const QString &list, const QStringList &types, const QString &app);
// Programa predeterminado de un tipo en ese texto, o vacío.
QString assignee(const QString &list, const QString &type);
// Acceso del menú con la lista de tipos al día.
QString refreshedEntry(const QString &entry);

bool isDefault(const QString &group);
bool makeDefault(const QString &group);
// Las instalaciones anteriores declaraban cuatro tipos, y al actualizar ese archivo no cambia.
void refreshMenuEntry();
}
