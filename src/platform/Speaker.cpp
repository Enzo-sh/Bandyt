#include "Speaker.h"
#include <QFileInfo>
#include <QStandardPaths>

Speaker::Speaker(QObject *parent) : QObject(parent)
{
    for (const char *p : {"spd-say", "espeak-ng", "espeak"})
        if (m_program.isEmpty())
            m_program = QStandardPaths::findExecutable(p);
    connect(&m_process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        if (m_at < 0)
            return;
        if (code != 0 || status != QProcess::NormalExit) {
            stop();
            emit failed();
            return;
        }
        ++m_at;
        next();
    });
}

Speaker::~Speaker() { stop(); }

void Speaker::speak(const QString &owner, const QStringList &texts, int from, const QString &language, double rate)
{
    stop();
    if (!available() || from < 0 || from >= texts.size())
        return;
    m_owner = owner;
    m_texts = texts;
    m_language = language.size() == 2 ? language : QString("es");
    m_rate = rate;
    m_at = from;
    emit speakingChanged();
    next();
}

void Speaker::next()
{
    if (m_at >= m_texts.size())
        return stop();
    emit reached(m_owner, m_at);
    const QString text = m_texts[m_at];
    QStringList args;
    if (QFileInfo(m_program).fileName() == "spd-say")
        args = {"-w", "-l", m_language, "-r", QString::number(qBound(-100, int((m_rate - 1) * 60), 100)), "--", text};
    else
        args = {"-v", m_language, "-s", QString::number(qBound(80, int(165 * m_rate), 400)), "--", text};
    m_process.start(m_program, args);
}

void Speaker::stop()
{
    if (m_at < 0)
        return;
    m_at = -1;
    m_texts.clear();
    m_owner.clear();
    if (m_process.state() != QProcess::NotRunning) {
        m_process.kill();
        m_process.waitForFinished(500);
        // Lo que ya estaba en la cola del servicio de voz seguiría sonando.
        if (QFileInfo(m_program).fileName() == "spd-say")
            QProcess::startDetached(m_program, {"-C"});
    }
    emit speakingChanged();
}
