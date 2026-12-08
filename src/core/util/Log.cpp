#include "core/util/Log.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QMutex>
#include <QTextStream>
#include <cstdio>

Q_LOGGING_CATEGORY(lcCamera, "tetherstudio.camera")
Q_LOGGING_CATEGORY(lcSession, "tetherstudio.session")
Q_LOGGING_CATEGORY(lcApp, "tetherstudio.app")

namespace tetherstudio::Log {

namespace {

struct State {
    QMutex mutex;
    QString path;
    qint64 maxBytes = 0;
    int keep = 0;
    QtMessageHandler previous = nullptr;
    bool installed = false;
};

State& state() {
    // A propósito sin destruir: otros hilos o destructores estáticos pueden
    // registrar algo después de main().
    static State* s = new State;
    return *s;
}

// Si escribir el registro provocara otro mensaje (Qt avisando), no se vuelve a
// entrar en el mutex: se reenvía a la consola y listo.
thread_local bool inHandler = false;

const char* level(QtMsgType type) {
    switch (type) {
        case QtDebugMsg: return "DEBUG";
        case QtInfoMsg: return "INFO ";
        case QtWarningMsg: return "AVISO";
        case QtCriticalMsg: return "ERROR";
        case QtFatalMsg: return "FATAL";
    }
    return "?";
}

void rotate(State& s) {
    // tetherstudio.log → .1 → .2 … y se borra la más vieja.
    QFile::remove(s.path + QStringLiteral(".%1").arg(s.keep - 1));
    for (int i = s.keep - 2; i >= 1; --i)
        QFile::rename(s.path + QStringLiteral(".%1").arg(i),
                      s.path + QStringLiteral(".%1").arg(i + 1));
    QFile::rename(s.path, s.path + QStringLiteral(".1"));
}

void handler(QtMsgType type, const QMessageLogContext& context, const QString& message) {
    State& s = state();
    QtMessageHandler previous = nullptr;
    if (!inHandler) {
        inHandler = true;
        QMutexLocker lock(&s.mutex);
        previous = s.previous;
        if (s.installed) {
            if (QFileInfo(s.path).size() > s.maxBytes) rotate(s);
            QFile file(s.path);
            if (file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
                QTextStream out(&file);
                out << QDateTime::currentDateTime().toString(Qt::ISODateWithMs) << ' '
                    << level(type) << ' ' << (context.category ? context.category : "default")
                    << ": " << message << '\n';
            }
        }
        lock.unlock();
        inHandler = false;
    } else {
        QMutexLocker lock(&s.mutex);
        previous = s.previous;
    }
    if (previous)
        previous(type, context, message);
    else  // sin manejador anterior: la salida normal de Qt (consola) se mantiene
        fprintf(stderr, "%s\n", qPrintable(qFormatLogMessage(type, context, message)));
}

}  // namespace

QString install(const QString& dir, qint64 maxBytes, int keep) {
    State& s = state();
    QDir().mkpath(dir);
    {
        QMutexLocker lock(&s.mutex);
        s.path = QDir(dir).filePath(QStringLiteral("tetherstudio.log"));
        s.maxBytes = std::max<qint64>(4096, maxBytes);
        s.keep = std::max(2, keep);
        if (!s.installed) s.previous = qInstallMessageHandler(handler);
        s.installed = true;
        return s.path;
    }
}

void uninstall() {
    State& s = state();
    QMutexLocker lock(&s.mutex);
    if (!s.installed) return;
    qInstallMessageHandler(s.previous);
    s.installed = false;
    s.previous = nullptr;
}

QString path() {
    State& s = state();
    QMutexLocker lock(&s.mutex);
    return s.installed ? s.path : QString();
}

QStringList tail(int maxLines) {
    // Rutas bajo el mutex; la lectura fuera, para no frenar a quien registra.
    QStringList files;
    {
        State& s = state();
        QMutexLocker lock(&s.mutex);
        if (s.path.isEmpty()) return {};
        for (int i = s.keep - 1; i >= 0; --i)
            files << (i == 0 ? s.path : s.path + QStringLiteral(".%1").arg(i));
    }
    QStringList lines;
    for (const QString& name : std::as_const(files)) {
        QFile file(name);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) continue;
        lines += QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    }
    return lines.size() > maxLines ? lines.mid(lines.size() - maxLines) : lines;
}

}  // namespace tetherstudio::Log
