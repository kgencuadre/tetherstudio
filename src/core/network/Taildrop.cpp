#include "core/network/Taildrop.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <algorithm>

#include "core/network/TailscaleProcess.h"
#include "core/util/Log.h"

namespace tetherstudio {

namespace {

constexpr int kListTimeoutMs = 10'000;
constexpr int kSendTimeoutMs = 60'000;
constexpr auto kMacAppCli = "/Applications/Tailscale.app/Contents/MacOS/Tailscale";
constexpr auto kWindowsCli = "C:/Program Files/Tailscale/tailscale.exe";

QString firstLine(const QByteArray& out) {
    return QString::fromUtf8(out).trimmed().section(QLatin1Char('\n'), 0, 0).left(200);
}

// Nombre de archivo sin separadores ni caracteres que estorben en otro sistema.
QString safeFileName(const QString& name) {
    QString clean = name;
    clean.replace(QRegularExpression(QStringLiteral(R"([\\/:*?"<>|\x00-\x1f])")),
                  QStringLiteral("-"));
    clean = clean.trimmed();
    if (clean.isEmpty() || clean.startsWith(QLatin1Char('.')))
        clean.prepend(QStringLiteral("lista"));
    if (!clean.endsWith(QStringLiteral(".txt"), Qt::CaseInsensitive))
        clean += QStringLiteral(".txt");
    return clean;
}

}  // namespace

Taildrop::Taildrop(QString cli, QObject* parent)
    : QObject(parent), cli_(cli.isEmpty() ? locateCli() : std::move(cli)) {
    input_ = needsStdin(cli_) ? Input::Stdin : Input::File;
    qRegisterMetaType<Device>();
    qRegisterMetaType<QVector<Device>>();
    qRegisterMetaType<Result>();
}

Taildrop::~Taildrop() {
    for (QProcess* p : {lister_.data(), sender_.data()})
        if (p) {
            p->disconnect(this);
            p->kill();
            p->waitForFinished(1000);
        }
}

QString Taildrop::locateCli() {
    const QString forced = qEnvironmentVariable("TETHERSTUDIO_TAILSCALE");
    if (!forced.isEmpty()) return forced;
    const QString inPath = QStandardPaths::findExecutable(QStringLiteral("tailscale"));
    if (!inPath.isEmpty()) return inPath;
    if (QFileInfo(QString::fromLatin1(kMacAppCli)).isExecutable())
        return QString::fromLatin1(kMacAppCli);
    if (QFileInfo(QString::fromLatin1(kWindowsCli)).isExecutable())
        return QString::fromLatin1(kWindowsCli);
    return {};
}

QString Taildrop::notInstalledMessage() { return tr("Tailscale no está instalado"); }

bool Taildrop::needsStdin(const QString& cli) {
    return cli.contains(QLatin1String(".app/Contents/MacOS/"), Qt::CaseInsensitive);
}

QString Taildrop::stampedName(const QString& base, const QDateTime& at) {
    QString name = base.trimmed();
    if (name.endsWith(QStringLiteral(".txt"), Qt::CaseInsensitive)) name.chop(4);
    if (name.isEmpty()) name = QStringLiteral("lista");
    return name + QLatin1Char(' ') + at.toString(QStringLiteral("yyyy-MM-dd HH-mm-ss"));
}

bool Taildrop::isValidDevice(const QString& name) {
    static const QRegularExpression valid(QStringLiteral(R"(^[A-Za-z0-9][A-Za-z0-9.-]{0,252}$)"));
    return valid.match(name).hasMatch();
}

bool Taildrop::isStopped(const QByteArray& json) {
    const QString state =
        QJsonDocument::fromJson(json).object().value(QStringLiteral("BackendState")).toString();
    return !state.isEmpty() && state != QStringLiteral("Running");
}

QVector<Taildrop::Device> Taildrop::parseStatus(const QByteArray& json) {
    QVector<Device> out;
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isObject()) return out;
    const QJsonObject peers = doc.object().value(QStringLiteral("Peer")).toObject();
    for (auto it = peers.begin(); it != peers.end(); ++it) {
        const QJsonObject p = it.value().toObject();
        // MagicDNS: «imac-kevin.tail1.ts.net.» → «imac-kevin».
        QString name =
            p.value(QStringLiteral("DNSName")).toString().section(QLatin1Char('.'), 0, 0);
        if (name.isEmpty()) name = p.value(QStringLiteral("HostName")).toString();
        if (!isValidDevice(name)) continue;
        Device d;
        d.name = name;
        d.label = p.value(QStringLiteral("HostName")).toString();
        if (d.label.isEmpty()) d.label = name;
        d.os = p.value(QStringLiteral("OS")).toString();
        d.online = p.value(QStringLiteral("Online")).toBool();
        out << d;
    }
    std::sort(out.begin(), out.end(), [](const Device& a, const Device& b) {
        if (a.online != b.online) return a.online;
        const bool macA = a.os == QStringLiteral("macOS");
        const bool macB = b.os == QStringLiteral("macOS");
        if (macA != macB) return macA;
        return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
    });
    return out;
}

QProcess* Taildrop::run(const QStringList& args, int timeoutMs) {
    return prepareTailscaleProcess(cli_, args, timeoutMs, this);
}

// En Windows, QProcess avisa de «no se pudo arrancar» dentro de start(), al
// momento: las señales se conectan antes, o el aviso se pierde y no termina nunca.
void Taildrop::start(QProcess* proc) { proc->start(); }

void Taildrop::listDevices() {
    if (lister_) return;  // ya se está leyendo
    if (cli_.isEmpty()) {
        QTimer::singleShot(0, this, [this] { emit devicesListed({}, notInstalledMessage()); });
        return;
    }
    QProcess* proc = run({QStringLiteral("status"), QStringLiteral("--json")}, kListTimeoutMs);
    // Se arranca al final, con las señales ya conectadas (ver start()).
    lister_ = proc;
    connect(proc, &QProcess::errorOccurred, this, [this, proc](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart) return;  // el resto llega por finished
        lister_.clear();
        proc->deleteLater();
        emit devicesListed({}, notInstalledMessage());
    });
    connect(proc, &QProcess::finished, this, [this, proc](int code, QProcess::ExitStatus status) {
        lister_.clear();  // ya se puede pedir otra lista, también desde devicesListed
        proc->deleteLater();
        const QByteArray out = proc->readAllStandardOutput();
        if (status != QProcess::NormalExit || code != 0) {
            const QString detail = firstLine(proc->readAllStandardError());
            qCWarning(lcApp).noquote() << "Taildrop: no se pudo listar:" << code << detail;
            emit devicesListed({}, detail.isEmpty() ? tr("Tailscale no responde") : detail);
            return;
        }
        // Sin una respuesta legible no se puede decir que la red esté vacía.
        if (!QJsonDocument::fromJson(out).isObject()) {
            const QString detail = firstLine(out);
            emit devicesListed({}, detail.isEmpty() ? tr("Tailscale no responde")
                                                    : tr("Tailscale respondió: %1").arg(detail));
            return;
        }
        if (isStopped(out)) {
            emit devicesListed(
                {}, tr("Tailscale está desconectado: ábrelo y conéctate a la red del estudio"));
            return;
        }
        const QVector<Device> devices = parseStatus(out);
        qCInfo(lcApp) << "Taildrop:" << devices.size() << "equipos en la red";
        emit devicesListed(devices, {});
    });
    start(proc);
}

void Taildrop::finishSend(Result result, const QString& detail) {
    sendDir_.reset();  // borra el .txt temporal
    // Cada envío deja rastro: sin esto, un fallo en el estudio no se puede explicar.
    if (result == Result::Sent)
        qCInfo(lcApp) << "Taildrop: enviado";
    else
        qCWarning(lcApp).noquote() << "Taildrop: no enviado" << int(result) << detail;
    emit finished(result, detail);
}

void Taildrop::send(const QString& text, const QString& fileName, const QString& device) {
    auto later = [this](Result r, const QString& detail) {
        QTimer::singleShot(0, this, [this, r, detail] { emit finished(r, detail); });
    };
    if (sender_) return later(Result::Failed, tr("Ya se está enviando"));
    if (!isValidDevice(device)) return later(Result::Failed, tr("Nombre de equipo no válido"));
    if (cli_.isEmpty()) return later(Result::NotInstalled, {});
    qCInfo(lcApp).noquote() << "Taildrop: enviando" << safeFileName(fileName) << "a" << device
                            << text.toUtf8().size() << "bytes con" << cli_;

    QStringList args{QStringLiteral("file"), QStringLiteral("cp")};
    if (input_ == Input::Stdin) {
        // «--name=…» en un solo argumento: el nombre nunca se toma por otra opción.
        args << QStringLiteral("--name=") + safeFileName(fileName) << QStringLiteral("-");
    } else {
        // Un .txt de verdad, con su nombre, en una carpeta temporal que se borra al terminar.
        sendDir_ = std::make_unique<QTemporaryDir>();
        const QString path =
            sendDir_->isValid() ? sendDir_->filePath(safeFileName(fileName)) : QString();
        QFile file(path);
        if (path.isEmpty() || !file.open(QIODevice::WriteOnly) ||
            file.write(text.toUtf8()) != text.toUtf8().size()) {
            sendDir_.reset();
            return later(Result::Failed, tr("No se pudo preparar el archivo para enviar"));
        }
        file.close();
        args << QDir::toNativeSeparators(path);
    }
    args << device + QLatin1Char(':');
    QProcess* proc = run(args, kSendTimeoutMs);
    sender_ = proc;
    if (input_ == Input::Stdin)
        connect(proc, &QProcess::started, proc, [proc, data = text.toUtf8()] {
            proc->write(data);
            proc->closeWriteChannel();
        });
    connect(proc, &QProcess::errorOccurred, this, [this, proc](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart) return;
        sender_.clear();
        proc->deleteLater();
        finishSend(Result::NotInstalled, {});
    });
    connect(proc, &QProcess::finished, this, [this, proc](int code, QProcess::ExitStatus status) {
        sender_.clear();  // ya se puede enviar otra vez, también desde finished
        proc->deleteLater();
        if (status == QProcess::NormalExit && code == 0) return finishSend(Result::Sent, {});
        const QString detail = firstLine(proc->readAllStandardError());
        if (proc->property("timedOut").toBool())
            return finishSend(Result::Failed, tr("Tiempo agotado"));
        if (status != QProcess::NormalExit)
            return finishSend(Result::Failed, detail.isEmpty()
                                                  ? tr("Tailscale se cerró de forma inesperada")
                                                  : detail);
        const bool offline = detail.contains(QStringLiteral("offline"), Qt::CaseInsensitive) ||
                             detail.contains(QStringLiteral("not online"), Qt::CaseInsensitive);
        finishSend(offline ? Result::Offline : Result::Failed, detail);
    });
    start(proc);
}

}  // namespace tetherstudio
