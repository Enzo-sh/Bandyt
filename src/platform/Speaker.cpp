#include "Speaker.h"
#include <QFileInfo>
#include <QLocale>
#include <QStandardPaths>
#ifdef Q_OS_WIN
#include <windows.h>
#include <sapi.h>
#endif

Speaker::Speaker(QObject *parent) : QObject(parent)
{
#ifdef Q_OS_WIN
    m_poll.setInterval(80);
    connect(&m_poll, &QTimer::timeout, this, [this] {
        SPVOICESTATUS s{};
        const bool ok = m_voice && SUCCEEDED(m_voice->GetStatus(&s, nullptr));
        if (!ok || s.dwRunningState == SPRS_DONE) {
            m_poll.stop();
            sentenceDone(ok);
        }
    });
#else
    for (const char *p : {"spd-say", "espeak-ng", "espeak"})
        if (m_program.isEmpty())
            m_program = QStandardPaths::findExecutable(p);
    connect(&m_process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) { sentenceDone(code == 0 && status == QProcess::NormalExit); });
#endif
}

Speaker::~Speaker()
{
    stop();
#ifdef Q_OS_WIN
    if (m_voice)
        m_voice->Release();
#endif
}

void Speaker::sentenceDone(bool ok)
{
    if (m_at < 0)
        return;
    if (!ok) {
        stop();
        emit failed();
        return;
    }
    ++m_at;
    next();
}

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
#ifdef Q_OS_WIN
    if (!m_voice && FAILED(CoCreateInstance(CLSID_SpVoice, nullptr, CLSCTX_ALL, IID_ISpVoice, reinterpret_cast<void **>(&m_voice))))
        return sentenceDone(false);
    // Windows elige, entre las voces instaladas, la que corresponde al idioma.
    const QString name = QLocale(m_language).name().replace('_', '-');
    const LCID lcid = LocaleNameToLCID(reinterpret_cast<const wchar_t *>(name.utf16()), 0);
    const QString xml = lcid ? QString("<lang langid=\"%1\">%2</lang>").arg(lcid, 0, 16).arg(text.toHtmlEscaped()) : text.toHtmlEscaped();
    m_voice->SetRate(qBound(-10, int((m_rate - 1) * 8), 10));
    if (FAILED(m_voice->Speak(reinterpret_cast<const wchar_t *>(xml.utf16()), SPF_ASYNC | SPF_IS_XML, nullptr)))
        return sentenceDone(false);
    m_poll.start();
#else
    QStringList args;
    if (QFileInfo(m_program).fileName() == "spd-say")
        args = {"-w", "-l", m_language, "-r", QString::number(qBound(-100, int((m_rate - 1) * 60), 100)), "--", text};
    else
        args = {"-v", m_language, "-s", QString::number(qBound(80, int(165 * m_rate), 400)), "--", text};
    m_process.start(m_program, args);
#endif
}

void Speaker::stop()
{
    if (m_at < 0)
        return;
    m_at = -1;
    m_texts.clear();
    m_owner.clear();
#ifdef Q_OS_WIN
    m_poll.stop();
    if (m_voice)
        m_voice->Speak(nullptr, SPF_PURGEBEFORESPEAK | SPF_ASYNC, nullptr);
#else
    if (m_process.state() != QProcess::NotRunning) {
        m_process.kill();
        m_process.waitForFinished(500);
        // Lo que ya estaba en la cola del servicio de voz seguiría sonando.
        if (QFileInfo(m_program).fileName() == "spd-say")
            QProcess::startDetached(m_program, {"-C"});
    }
#endif
    emit speakingChanged();
}
