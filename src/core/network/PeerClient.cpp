#include "core/network/PeerClient.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSet>
#include <QUrl>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>
#include <limits>
#include <memory>

#include "core/media/HashCache.h"
#include "core/network/StudioKey.h"
#include "core/util/AtomicFile.h"
#include "core/session/SessionName.h"

namespace tetherstudio {

namespace {

constexpr qsizetype kMaxTextChars = 256;
constexpr qsizetype kSha256HexChars = 64;
constexpr int kHttpOk = 200;
constexpr int kHttpAccepted = 202;
constexpr int kHttpPartial = 206;
constexpr int kHttpRangeNotSatisfiable = 416;
constexpr int kHttpUnauthorized = 401;
constexpr int kHttpNotFound = 404;

/// Texto de longitud razonable; `required` exige que no esté vacío.
bool isText(const QJsonValue& value, bool required = false) {
    if (!value.isString())
        return false;
    const qsizetype length = value.toString().size();
    return length <= kMaxTextChars && (!required || length > 0);
}

/// Lista opcional de textos cortos (las `features` de hello).
std::optional<QStringList> optionalTextList(const QJsonValue& value) {
    constexpr qsizetype kMaxItems = 32;
    if (value.isUndefined() || value.isNull())
        return QStringList{};
    if (!value.isArray() || value.toArray().size() > kMaxItems)
        return std::nullopt;
    QStringList list;
    for (const QJsonValue& item : value.toArray()) {
        if (!isText(item, true))
            return std::nullopt;
        list.append(item.toString());
    }
    return list;
}

/// Campo opcional: ausente vale como texto vacío.
bool isOptionalText(const QJsonValue& value) {
    return value.isUndefined() || value.isNull() || isText(value);
}

bool isDigit(QChar c) {
    return c >= QLatin1Char('0') && c <= QLatin1Char('9');
}

bool isLowerHex(QChar c) {
    return isDigit(c) || (c >= QLatin1Char('a') && c <= QLatin1Char('f'));
}

bool isHex(QChar c) {
    return isLowerHex(c) || (c >= QLatin1Char('A') && c <= QLatin1Char('F'));
}

/// Vacío o «#rrggbb».
bool isColor(const QString& color) {
    constexpr qsizetype kColorChars = 7;
    if (color.isEmpty())
        return true;
    return color.size() == kColorChars && color.front() == QLatin1Char('#')
           && std::ranges::all_of(color.sliced(1), isHex);
}

bool isSha256(const QString& hex) {
    return hex.size() == kSha256HexChars && std::ranges::all_of(hex, isLowerHex);
}

Result<QJsonObject> objectOf(const QByteArray& body) {
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(body, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject())
        return fail(PeerClient::tr("El otro puesto contestó algo que no es JSON válido."));
    return doc.object();
}

std::optional<PeerSession> sessionOf(const QJsonValue& value) {
    if (!value.isObject())
        return std::nullopt;
    const QJsonObject entry = value.toObject();
    const QString id = entry.value(QStringLiteral("id")).toString();
    const QDateTime createdAt =
        QDateTime::fromString(entry.value(QStringLiteral("createdAt")).toString(), Qt::ISODateWithMs);
    const qint64 photoCount = entry.value(QStringLiteral("photoCount")).toInteger(-1);
    if (!PeerProtocol::isSessionId(id) || !isText(entry.value(QStringLiteral("name")))
        || !isOptionalText(entry.value(QStringLiteral("profileId"))) || !createdAt.isValid()
        || photoCount < 0 || photoCount > std::numeric_limits<int>::max())
        return std::nullopt;
    return PeerSession{id, entry.value(QStringLiteral("name")).toString(), createdAt,
                       static_cast<int>(photoCount), entry.value(QStringLiteral("profileId")).toString()};
}

std::optional<PeerFile> fileOf(const QJsonValue& value) {
    if (!value.isObject())
        return std::nullopt;
    const QJsonObject entry = value.toObject();
    const QString name = entry.value(QStringLiteral("name")).toString();
    const QString sha256 = entry.value(QStringLiteral("sha256")).toString();
    const qint64 size = entry.value(QStringLiteral("size")).toInteger(-1);
    if (!SessionName::isSafeFileName(name) || !isSha256(sha256) || size < 0)
        return std::nullopt;
    return PeerFile{name, size, sha256};
}

}  // namespace

PeerClient::PeerClient(QHostAddress address, const QString& studioKey, quint16 port, QObject* parent)
    : QObject(parent),
      manager_(new QNetworkAccessManager(this)),
      address_(std::move(address)),
      key_(StudioKey::normalize(studioKey)),
      port_(port) {
    // Directo por Tailscale: nunca por un proxy del sistema, que vería la clave.
    manager_->setProxy(QNetworkProxy::NoProxy);
}

PeerClient::~PeerClient() = default;

void PeerClient::hello(Done<PeerStation> done) {
    getJson(QStringLiteral("/peer/v1/hello"), [done = std::move(done)](Result<QByteArray> body) {
        done(body.and_then(&PeerClient::parseHello));
    });
}

void PeerClient::sessions(Done<QVector<PeerSession>> done) {
    getJson(QStringLiteral("/peer/v1/sessions"), [done = std::move(done)](Result<QByteArray> body) {
        done(body.and_then(&PeerClient::parseSessions));
    });
}

void PeerClient::profiles(Done<QVector<PeerProfile>> done) {
    getJson(QStringLiteral("/peer/v1/profiles"), [done = std::move(done)](Result<QByteArray> body) {
        done(body.and_then(&PeerClient::parseProfiles));
    });
}

void PeerClient::peers(Done<QVector<PeerListing>> done) {
    getJson(QStringLiteral("/peer/v1/peers"), [done = std::move(done)](Result<QByteArray> body) {
        done(body.and_then(&PeerClient::parsePeers));
    });
}

void PeerClient::profileFile(const QString& id, Done<QByteArray> done) {
    if (!PeerProtocol::isSessionId(id)) {
        failLater(std::move(done), tr("Ese perfil no tiene un identificador válido."));
        return;
    }
    getJson(QStringLiteral("/peer/v1/profiles/") + id, std::move(done));
}

void PeerClient::sessionDetail(const QString& id, Done<PeerSessionDetail> done) {
    const auto parse = [done = std::move(done), id](Result<QByteArray> body) {
        done(body.and_then([&](const QByteArray& bytes) { return parseDetail(bytes, id); }));
    };
    if (!PeerProtocol::isSessionId(id)) {
        failLater<QByteArray>(parse, tr("Esa sesión no tiene un identificador válido."));
        return;
    }
    getJson(QStringLiteral("/peer/v1/sessions/") + id, parse);
}

Result<QNetworkRequest> PeerClient::requestFor(const QString& path) const {
    if (!PeerProtocol::isAllowedAddress(address_))
        return fail(tr("Los puestos solo se hablan por Tailscale, no por %1.").arg(address_.toString()));
    QUrl url;
    url.setScheme(QStringLiteral("http"));
    url.setHost(address_.toString());
    url.setPort(port_);
    url.setPath(path, QUrl::DecodedMode);  // un «#» o un espacio del nombre viajan codificados
    QNetworkRequest request(url);
    request.setRawHeader("Authorization", "Bearer " + key_.toUtf8());
    request.setTransferTimeout(timeoutMs_);
    // Nunca seguir una redirección: el otro puesto no puede mandarnos a otra parte.
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    return request;
}

void PeerClient::getJson(const QString& path, Done<QByteArray> done) {
    const auto request = requestFor(path);
    if (!request) {
        failLater(std::move(done), request.error());
        return;
    }
    QNetworkReply* reply = manager_->get(*request);
    auto tooBig = std::make_shared<bool>(false);
    const auto checkSize = [reply, tooBig](qint64 bytes) {
        if (bytes > kMaxJsonBytes && !*tooBig) {
            *tooBig = true;
            reply->abort();
        }
    };
    connect(reply, &QNetworkReply::metaDataChanged, this, [reply, checkSize] {
        checkSize(reply->header(QNetworkRequest::ContentLengthHeader).toLongLong());
    });
    connect(reply, &QNetworkReply::downloadProgress, this,
            [checkSize](qint64 received, qint64) { checkSize(received); });
    connect(reply, &QNetworkReply::finished, this, [reply, tooBig, done = std::move(done)] {
        reply->deleteLater();
        done(bodyOf(*reply, *tooBig));
    });
}

void PeerClient::postChanges(const QString& id, const QJsonObject& registers, Done<void> done) {
    if (!PeerProtocol::isSessionId(id)) {
        failLater(std::move(done), tr("Esa sesión no tiene un identificador válido."));
        return;
    }
    const QByteArray body =
        QJsonDocument(QJsonObject{{QStringLiteral("registers"), registers}}).toJson(QJsonDocument::Compact);
    if (body.size() > PeerProtocol::kMaxBodyBytes) {
        failLater(std::move(done), tr("Hay demasiadas marcas para mandarlas de una vez."));
        return;
    }
    auto request = requestFor(QStringLiteral("/peer/v1/sessions/%1/changes").arg(id));
    if (!request) {
        failLater(std::move(done), request.error());
        return;
    }
    request->setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    QNetworkReply* reply = manager_->post(*request, body);
    connect(reply, &QNetworkReply::finished, this, [reply, done = std::move(done)] {
        reply->deleteLater();
        done(checkReply(*reply, false, {kHttpAccepted}));
    });
}

void PeerClient::postHandoff(const QString& sessionId, const QString& from, Done<void> done) {
    if (!PeerProtocol::isSessionId(sessionId)) {
        failLater(std::move(done), tr("Esa sesión no tiene un identificador válido."));
        return;
    }
    auto request = requestFor(QStringLiteral("/peer/v1/handoff"));
    if (!request) {
        failLater(std::move(done), request.error());
        return;
    }
    const QByteArray body = QJsonDocument(QJsonObject{{QStringLiteral("sessionId"), sessionId},
                                                      {QStringLiteral("from"), from}})
                                .toJson(QJsonDocument::Compact);
    request->setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    QNetworkReply* reply = manager_->post(*request, body);
    connect(reply, &QNetworkReply::finished, this, [reply, done = std::move(done)] {
        reply->deleteLater();
        done(checkReply(*reply, false, {kHttpAccepted}));
    });
}

Status PeerClient::checkReply(QNetworkReply& reply, bool tooBig, std::initializer_list<int> okStatuses) {
    if (tooBig)
        return fail(tr("El otro puesto contestó demasiados datos."));
    const int status = reply.attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status == kHttpUnauthorized)
        return fail(tr("La clave del estudio no coincide con la del otro puesto."));
    if (status == kHttpNotFound)
        return fail(tr("El otro puesto ya no tiene eso."));
    if (reply.error() == QNetworkReply::OperationCanceledError)
        return fail(tr("El otro puesto no contestó a tiempo."));
    if (status != 0 && std::ranges::find(okStatuses, status) == okStatuses.end())
        return fail(tr("El otro puesto contestó con un error (%1).").arg(status));
    if (reply.error() != QNetworkReply::NoError || status == 0)
        return fail(tr("No se pudo hablar con el otro puesto: %1").arg(reply.errorString()));
    return {};
}

Result<QByteArray> PeerClient::bodyOf(QNetworkReply& reply, bool tooBig) {
    if (const Status ok = checkReply(reply, tooBig, {kHttpOk}); !ok)
        return fail(ok.error());
    const QByteArray body = reply.read(kMaxJsonBytes + 1);
    if (body.size() > kMaxJsonBytes)
        return fail(tr("El otro puesto contestó demasiados datos."));
    return body;
}

/// Una descarga en curso; la comparten las señales de su respuesta.
struct PeerClient::Download {
    PeerFile file;
    QString destDir;
    QString part;
    Done<QString> done;
    QFile out;
    qint64 offset = 0;   ///< bytes que ya había en el .part
    QString error;       ///< motivo para cortar, si lo hay
    bool discardPart = false;
};

void PeerClient::downloadPhoto(const QString& sessionId, const PeerFile& file, const QString& destDir,
                               Done<QString> done) {
    if (!PeerProtocol::isSessionId(sessionId) || !SessionName::isSafeFileName(file.name)
        || !isSha256(file.sha256) || file.size < 0) {
        failLater(std::move(done), tr("Esa foto no tiene un nombre o una huella válidos."));
        return;
    }
    auto request = requestFor(QStringLiteral("/peer/v1/sessions/%1/photos/%2").arg(sessionId, file.name));
    if (!request) {
        failLater(std::move(done), request.error());
        return;
    }
    auto download = std::make_shared<Download>();
    download->file = file;
    download->destDir = destDir;
    download->part = QDir(destDir).filePath(file.name + QStringLiteral(".part"));
    download->done = std::move(done);
    // Un .part que no puede ser el comienzo de esta foto (o un enlace) se empieza de nuevo.
    const QFileInfo part(download->part);
    if (part.isSymLink() || part.size() > file.size)
        QFile::remove(download->part);
    download->offset = QFileInfo(download->part).exists() ? QFileInfo(download->part).size() : 0;
    if (QFileInfo::exists(download->part) && download->offset == file.size) {
        verifyAndRename(download);
        return;
    }
    if (download->offset > 0)
        request->setRawHeader("Range", "bytes=" + QByteArray::number(download->offset) + '-');
    startDownload(download, *request);
}

void PeerClient::startDownload(const std::shared_ptr<Download>& download, QNetworkRequest request) {
    QNetworkReply* reply = manager_->get(request);
    connect(reply, &QNetworkReply::metaDataChanged, this, [download, reply] { openPart(*download, *reply); });
    connect(reply, &QNetworkReply::readyRead, this, [download, reply] { writePart(*download, *reply); });
    connect(reply, &QNetworkReply::finished, this, [this, download, reply] {
        reply->deleteLater();
        finishDownload(download, *reply);
    });
}

void PeerClient::openPart(Download& download, QNetworkReply& reply) {
    const int status = reply.attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (download.out.isOpen() || (status != kHttpOk && status != kHttpPartial))
        return;
    QIODevice::OpenMode mode = QIODevice::WriteOnly | QIODevice::Truncate;
    if (status == kHttpPartial) {
        const QByteArray expected = "bytes " + QByteArray::number(download.offset) + '-';
        if (!reply.rawHeader("Content-Range").startsWith(expected)) {
            download.error = tr("El otro puesto no siguió desde donde se cortó la copia.");
            reply.abort();
            return;
        }
        mode = QIODevice::WriteOnly | QIODevice::Append;
    } else {
        download.offset = 0;  // manda la foto entera: se empieza de cero
    }
    download.out.setFileName(download.part);
    if (!download.out.open(mode)) {
        download.error = tr("No se pudo escribir %1: %2").arg(download.part, download.out.errorString());
        reply.abort();
    }
}

void PeerClient::writePart(Download& download, QNetworkReply& reply) {
    if (!download.out.isOpen() || !download.error.isEmpty()) {
        reply.readAll();  // cuerpo de un error: no se guarda
        return;
    }
    const QByteArray chunk = reply.readAll();
    if (download.out.size() + chunk.size() > download.file.size) {
        download.error = tr("El otro puesto mandó más datos de los que tiene la foto.");
        download.discardPart = true;
        reply.abort();
        return;
    }
    if (download.out.write(chunk) != chunk.size()) {
        download.error = tr("No se pudo escribir %1: %2").arg(download.part, download.out.errorString());
        reply.abort();
    }
}

void PeerClient::finishDownload(const std::shared_ptr<Download>& download, QNetworkReply& reply) {
    download->out.close();
    const int status = reply.attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status == kHttpRangeNotSatisfiable)
        download->discardPart = true;  // el .part no encaja con la foto del otro
    Status ok = download->error.isEmpty() ? checkReply(reply, false, {kHttpOk, kHttpPartial})
                                          : Status(fail(download->error));
    if (ok && download->out.error() != QFileDevice::NoError)
        ok = fail(tr("No se pudo escribir %1: %2").arg(download->part, download->out.errorString()));
    if (!ok) {
        if (download->discardPart)
            QFile::remove(download->part);
        download->done(fail(ok.error()));
        return;
    }
    verifyAndRename(download);
}

void PeerClient::verifyAndRename(const std::shared_ptr<Download>& download) {
    QtConcurrent::run([part = download->part] { return sha256OfFile(part); })
        .then(this, [download](const QString& sha256) {
            const PeerFile& file = download->file;
            if (QFileInfo(download->part).size() != file.size || sha256 != file.sha256) {
                QFile::remove(download->part);
                download->done(fail(tr("La copia de %1 llegó dañada; se descartó.").arg(file.name)));
                return;
            }
            // rename() no pisa: si otra copia ocupó el nombre entre medias, falla y el .part queda.
            const QString target = AtomicFile::uniquePath(download->destDir, file.name);
            if (!QFile::rename(download->part, target)) {
                download->done(fail(tr("No se pudo guardar %1.").arg(target)));
                return;
            }
            download->done(target);
        });
}

Result<PeerStation> PeerClient::parseHello(const QByteArray& body) {
    const auto object = objectOf(body);
    if (!object)
        return fail(object.error());
    const QJsonValue color = object->value(QStringLiteral("color"));
    const QJsonValue protocol = object->value(QStringLiteral("protocol"));
    constexpr int kMaxProtocol = 1000;
    const bool protocolOk = protocol.isUndefined()
        || (protocol.isDouble() && protocol.toDouble() == protocol.toInt()
            && protocol.toInt() >= 1 && protocol.toInt() <= kMaxProtocol);
    if (!protocolOk || !isText(object->value(QStringLiteral("stationId")), true)
        || !isOptionalText(object->value(QStringLiteral("name")))
        || !isOptionalText(object->value(QStringLiteral("version"))) || !isOptionalText(color)
        || !isColor(color.toString()))
        return fail(tr("El otro puesto no se presentó bien."));
    const auto features = optionalTextList(object->value(QStringLiteral("features")));
    if (!features)
        return fail(tr("El otro puesto no se presentó bien."));
    return PeerStation{object->value(QStringLiteral("stationId")).toString(),
                       object->value(QStringLiteral("name")).toString(), color.toString(),
                       object->value(QStringLiteral("version")).toString(),
                       protocol.toInt(kOldestPeerProtocol), *features};
}

Result<QVector<PeerSession>> PeerClient::parseSessions(const QByteArray& body) {
    const auto object = objectOf(body);
    if (!object)
        return fail(object.error());
    const QJsonValue list = object->value(QStringLiteral("sessions"));
    if (!list.isArray())
        return fail(tr("La lista de sesiones del otro puesto no se entiende."));
    QVector<PeerSession> sessions;
    for (const QJsonValue& value : list.toArray()) {
        auto session = sessionOf(value);
        if (!session)
            return fail(tr("La lista de sesiones del otro puesto trae una sesión inválida."));
        sessions.append(std::move(*session));
    }
    return sessions;
}

Result<QVector<PeerProfile>> PeerClient::parseProfiles(const QByteArray& body) {
    const auto object = objectOf(body);
    if (!object)
        return fail(object.error());
    const QJsonValue list = object->value(QStringLiteral("profiles"));
    if (!list.isArray())
        return fail(tr("La lista de perfiles del otro puesto no se entiende."));
    QVector<PeerProfile> profiles;
    for (const QJsonValue& value : list.toArray()) {
        const QJsonObject entry = value.toObject();
        const QString id = entry.value(QStringLiteral("id")).toString();
        if (!PeerProtocol::isSessionId(id) || !isText(entry.value(QStringLiteral("name")), true))
            return fail(tr("La lista de perfiles del otro puesto trae un perfil inválido."));
        profiles.append(PeerProfile{id, entry.value(QStringLiteral("name")).toString()});
    }
    return profiles;
}

Result<QVector<PeerListing>> PeerClient::parsePeers(const QByteArray& body) {
    const auto object = objectOf(body);
    if (!object)
        return fail(object.error());
    const QJsonValue list = object->value(QStringLiteral("peers"));
    if (!list.isArray())
        return fail(tr("La lista de puestos del otro puesto no se entiende."));
    constexpr int kMaxPort = 65535;
    QVector<PeerListing> peers;
    for (const QJsonValue& value : list.toArray()) {
        const QJsonObject entry = value.toObject();
        const QJsonValue port = entry.value(QStringLiteral("port"));
        const QString address = entry.value(QStringLiteral("address")).toString();
        const bool portOk = port.isDouble() && port.toDouble() == port.toInt() && port.toInt() >= 1
            && port.toInt() <= kMaxPort;
        if (!value.isObject() || !isText(entry.value(QStringLiteral("stationId")), true) || !portOk
            || !PeerProtocol::isAllowedAddress(QHostAddress(address))
            || !isOptionalText(entry.value(QStringLiteral("name")))
            || !isOptionalText(entry.value(QStringLiteral("host")))
            || !isOptionalText(entry.value(QStringLiteral("color"))))
            return fail(tr("La lista de puestos del otro puesto trae un puesto inválido."));
        peers.append(PeerListing{entry.value(QStringLiteral("stationId")).toString(),
                                 entry.value(QStringLiteral("name")).toString(),
                                 entry.value(QStringLiteral("host")).toString(),
                                 QHostAddress(address).toString(), static_cast<quint16>(port.toInt()),
                                 entry.value(QStringLiteral("color")).toString()});
    }
    return peers;
}

Result<PeerSessionDetail> PeerClient::parseDetail(const QByteArray& body, const QString& id) {
    const auto object = objectOf(body);
    if (!object)
        return fail(object.error());
    const QJsonValue session = object->value(QStringLiteral("session"));
    const QJsonValue sync = object->value(QStringLiteral("sync"));
    const QJsonValue files = object->value(QStringLiteral("files"));
    if (!session.isObject() || session[QStringLiteral("id")].toString() != id)
        return fail(tr("El otro puesto mandó otra sesión."));
    if (!(sync.isObject() || sync.isNull() || sync.isUndefined()) || !files.isArray())
        return fail(tr("El detalle de la sesión del otro puesto no se entiende."));

    PeerSessionDetail detail{session.toObject(), sync.toObject(), {}};
    QSet<QString> seen;
    for (const QJsonValue& value : files.toArray()) {
        auto file = fileOf(value);
        if (!file || seen.contains(file->name))
            return fail(tr("El otro puesto ofrece una foto con datos inválidos."));
        seen.insert(file->name);
        detail.files.append(std::move(*file));
    }
    return detail;
}

}  // namespace tetherstudio
