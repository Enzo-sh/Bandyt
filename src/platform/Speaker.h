#pragma once
#include <QObject>
#include <QProcess>
#include <QStringList>
#include <QTimer>

struct ISpVoice;

// Lee frases en voz alta con la voz del sistema: la de Windows, speech-dispatcher, o espeak-ng si no está.
class Speaker : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available CONSTANT)
    Q_PROPERTY(bool speaking READ speaking NOTIFY speakingChanged)
    Q_PROPERTY(QString owner READ owner NOTIFY speakingChanged)
public:
    explicit Speaker(QObject *parent = nullptr);
    ~Speaker() override;
    bool available() const
    {
#ifdef Q_OS_WIN
        return true;
#else
        return !m_program.isEmpty();
#endif
    }
    bool speaking() const { return m_at >= 0; }
    QString owner() const { return m_owner; }
    // rate: 1 es la velocidad normal.
    Q_INVOKABLE void speak(const QString &owner, const QStringList &texts, int from, const QString &language, double rate);
    Q_INVOKABLE void stop();

signals:
    void speakingChanged();
    void reached(const QString &owner, int index);
    void failed();

private:
    void next();
    void sentenceDone(bool ok);
#ifdef Q_OS_WIN
    ISpVoice *m_voice = nullptr;
    QTimer m_poll;
#endif
    QString m_program, m_owner, m_language;
    QStringList m_texts;
    QProcess m_process;
    double m_rate = 1;
    int m_at = -1;
};
