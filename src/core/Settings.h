#pragma once
#include <QQmlPropertyMap>
#include <QSettings>

// Preferencias del usuario. Cada clave es una propiedad observable desde QML
// (Settings.theme, Settings.searchEngine...). Los valores por defecto viven en
// Settings.cpp; una clave que no figura allí se rechaza.
class Settings : public QQmlPropertyMap
{
    Q_OBJECT
public:
    explicit Settings(const QString &filePath, QObject *parent = nullptr);

    QVariant get(const QString &key) const { return value(key); }
    Q_INVOKABLE void set(const QString &key, const QVariant &value);
    Q_INVOKABLE QVariant defaultFor(const QString &key) const;
    Q_INVOKABLE void resetAll();
    void sync() { m_store.sync(); }

    static const QVariantMap &defaults();

signals:
    void changed(const QString &key, const QVariant &value);

protected:
    QVariant updateValue(const QString &key, const QVariant &input) override;

private:
    void persist(const QString &key, const QVariant &value);
    QSettings m_store;
};
