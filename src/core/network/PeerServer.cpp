#include "core/network/PeerServer.h"

#include <QHttpHeaders>
#include <QHttpServer>
#include <QHttpServerConfiguration>
#include <QHttpServerRequest>
#include <QHttpServerResponder>
#include <QFile>
#include <QFileInfo>
#include <QFuture>
#include <QJsonDocument>
#include <QSet>
#include <QSysInfo>
#include <QUrlQuery>
#include <QUuid>
#include <QJsonArray>
#include <QJsonObject>
#include <QTcpServer>
#include <QtConcurrent/QtConcurrentMap>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>
#include <array>
#include <utility>

#include "core/media/PreviewStore.h"
#include "core/media/RawPreview.h"
#include "core/media/Thumbnailer.h"
#include "core/network/StudioKey.h"
#include "core/session/SessionName.h"
#include "core/session/SyncSidecar.h"
#include "core/util/Log.h"

namespace tetherstudio {

namespace {

constexpr QByteArrayView kBearer = "Bearer ";
constexpr int kLoopbackPrefix = 8;
constexpr int kTailnetPrefix = 10;

QHttpServerConfiguration configuration() {
    // Segunda barrera tras la dirección de escucha: solo Tailscale y el bucle local.
    const std::array<std::pair<QHostAddress, int>, 2> allowed{{
        {QHostAddress(QStringLiteral("100.64.0.0")), kTailnetPrefix},
        {QHostAddress(QStringLiteral("127.0.0.0")), kLoopbackPrefix},
    }};
    QHttpServerConfiguration config;
    config.setWhitelist(allowed);
    config.setMaximumBodySize(PeerServer::kMaxBodyBytes);
    return config;
}

QHttpServerResponse errorResponse(QHttpServerResponder::StatusCode status, const QString& message) {
    return QHttpServerResponse(QJsonObject{{QStringLiteral("error"), message}}, status);
}

QHttpServerResponse unauthorized() {
    return errorResponse(QHttpServerResponder::StatusCode::Unauthorized,
                         QStringLiteral("clave del estudio ausente o incorrecta"));
}

/// La lista que ven los otros puestos: sin rutas del disco ni portadas. Las
/// sesiones que no se pueden leer no se ofrecen.
QHttpServerResponse sessionsResponse(const std::optional<SessionStore>& store) {
    QJsonArray sessions;
    const QVector<SessionSummary> summaries = store ? store->list() : QVector<SessionSummary>{};
    for (const SessionSummary& summary : summaries) {
        if (!summary.error.isEmpty() || summary.id.isEmpty())
            continue;
        sessions.append(QJsonObject{
            {QStringLiteral("id"), summary.id},
            {QStringLiteral("name"), summary.name},
            {QStringLiteral("createdAt"), summary.createdAt.toString(Qt::ISODateWithMs)},
            {QStringLiteral("photoCount"), summary.photoCount},
            {QStringLiteral("profileId"), summary.profileId},
        });
    }
    return QHttpServerResponse(QJsonObject{{QStringLiteral("sessions"), sessions}});
}

/// Objeto JSON de un archivo pequeño; nulo si falta, sobra tamaño o no es un objeto.
QJsonValue readJsonObject(const QString& path, qint64 maxBytes) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return QJsonValue::Null;
    const QByteArray bytes = file.read(maxBytes + 1);
    const QJsonDocument doc = QJsonDocument::fromJson(bytes);
    if (bytes.size() > maxBytes || !doc.isObject())
        return QJsonValue::Null;
    return doc.object();
}

QJsonArray filesOf(const OpenedSession& opened, const HashCache& hashes) {
    QJsonArray files;
    for (const Photo& photo : opened.session.photos()) {
        const QFileInfo info(opened.photoPath(photo.file));
        const QString sha256 = hashes.sha256(info.filePath());
        if (sha256.isEmpty())
            continue;  // anotada pero no está en el disco: no hay nada que copiar
        files.append(QJsonObject{{QStringLiteral("name"), photo.file},
                                 {QStringLiteral("size"), info.size()},
                                 {QStringLiteral("sha256"), sha256}});
    }
    return files;
}

QHttpServerResponse notFound(const QString& what) {
    return errorResponse(QHttpServerResponder::StatusCode::NotFound, QStringLiteral("no existe ") + what);
}

/// La sesión se busca por id en la lista del almacén: el id nunca se usa como
/// ruta. Vacío si no hay ninguna legible con ese id.
QString folderOf(const std::optional<SessionStore>& store, const QString& id) {
    if (!store || !PeerServer::isSessionId(id))
        return {};
    for (const SessionSummary& summary : store->list()) {
        if (summary.id == id && summary.error.isEmpty())
            return summary.folder;
    }
    return {};
}

QHttpServerResponse sessionDetail(const std::optional<SessionStore>& store, const QString& id,
                                  const HashCache& hashes) {
    const QString folder = folderOf(store, id);
    if (folder.isEmpty())
        return notFound(QStringLiteral("esa sesión"));
    const auto opened = store->load(folder, false);
    const QJsonValue manifest = readJsonObject(folder + QStringLiteral("/session.json"),
                                               SessionStore::kMaxManifestBytes);
    if (!opened || manifest.isNull())
        return errorResponse(QHttpServerResponder::StatusCode::InternalServerError,
                             QStringLiteral("no se pudo leer la sesión"));
    return QHttpServerResponse(QJsonObject{
        {QStringLiteral("session"), manifest},
        {QStringLiteral("sync"), readJsonObject(SyncSidecar::pathFor(folder), SyncSidecar::kMaxBytes)},
        {QStringLiteral("files"), filesOf(*opened, hashes)},
    });
}

/// Intervalo de bytes, ambos extremos incluidos.
struct ByteRange {
    qint64 first = 0;
    qint64 last = 0;
};

/// Un único intervalo `bytes=a-b`, `bytes=a-` o `bytes=-n` ajustado al tamaño;
/// nulo si no se puede servir (sintaxis, varios intervalos o fuera del archivo).
std::optional<ByteRange> parseRange(QByteArrayView header, qint64 size) {
    constexpr QByteArrayView kUnit = "bytes=";
    if (!header.startsWith(kUnit) || size <= 0)
        return std::nullopt;
    const QByteArrayView spec = header.sliced(kUnit.size()).trimmed();
    const qsizetype dash = spec.indexOf('-');
    if (dash < 0 || spec.contains(','))
        return std::nullopt;
    const QByteArrayView from = spec.first(dash);
    const QByteArrayView to = spec.sliced(dash + 1);
    bool ok = false;
    if (from.isEmpty()) {  // los últimos n bytes
        const qint64 count = to.toLongLong(&ok);
        if (!ok || count <= 0)
            return std::nullopt;
        return ByteRange{std::max<qint64>(0, size - count), size - 1};
    }
    const qint64 first = from.toLongLong(&ok);
    if (!ok || first < 0 || first >= size)
        return std::nullopt;
    qint64 last = size - 1;
    if (!to.isEmpty()) {
        last = to.toLongLong(&ok);
        if (!ok || last < first)
            return std::nullopt;
    }
    return ByteRange{first, std::min(last, size - 1)};
}

QHttpServerResponse withHeaders(QHttpServerResponse response,
                                std::initializer_list<std::pair<QByteArrayView, QByteArray>> extra) {
    QHttpHeaders headers = response.headers();
    for (const auto& [name, value] : extra)
        headers.append(name, value);
    response.setHeaders(std::move(headers));
    return response;
}

/// Una foto anotada en el manifiesto, entera o el intervalo de `Range` (para
/// reanudar una copia cortada). El nombre nunca sale de la carpeta de la sesión.
QHttpServerResponse photoResponse(const std::optional<SessionStore>& store, const QString& id,
                                  const QString& name, const QByteArray& rangeHeader) {
    const QString folder = folderOf(store, id);
    if (folder.isEmpty())
        return notFound(QStringLiteral("esa sesión"));
    const auto opened = store->load(folder, false);
    if (!SessionName::isSafeFileName(name) || !opened)
        return notFound(QStringLiteral("esa foto"));
    const QVector<Photo> photos = opened->session.photos();
    if (std::ranges::none_of(photos, [&](const Photo& photo) { return photo.file == name; }))
        return notFound(QStringLiteral("esa foto"));

    QFile file(opened->photoPath(name));
    if (!file.open(QIODevice::ReadOnly))
        return notFound(QStringLiteral("esa foto"));
    const qint64 size = file.size();
    constexpr QByteArrayView kAcceptRanges = "Accept-Ranges";
    constexpr QByteArrayView kContentRange = "Content-Range";
    const QByteArray mime("application/octet-stream");
    if (rangeHeader.isEmpty())
        return withHeaders(QHttpServerResponse(mime, file.readAll()), {{kAcceptRanges, "bytes"}});

    const std::optional<ByteRange> range = parseRange(rangeHeader, size);
    if (!range)
        return withHeaders(
            QHttpServerResponse(QHttpServerResponder::StatusCode::RequestRangeNotSatisfiable),
            {{kContentRange, "bytes */" + QByteArray::number(size)}});
    if (!file.seek(range->first))
        return errorResponse(QHttpServerResponder::StatusCode::InternalServerError,
                             QStringLiteral("no se pudo leer la foto"));
    const QByteArray bytes = file.read(range->last - range->first + 1);
    return withHeaders(
        QHttpServerResponse(mime, bytes, QHttpServerResponder::StatusCode::PartialContent),
        {{kAcceptRanges, "bytes"},
         {kContentRange, "bytes " + QByteArray::number(range->first) + '-'
                             + QByteArray::number(range->last) + '/' + QByteArray::number(size)}});
}

/// Nombre sin extensión, para emparejar un RAW con su JPEG gemelo.
QString twinKey(const QString& file) {
    return QFileInfo(file).completeBaseName().toLower();
}

/// Fotos ligeras para el móvil, en orden de llegada: sin huellas ni eliminadas, y
/// una sola entrada por RAW+JPEG (la del JPEG, que da la vista previa más rápido).
QHttpServerResponse photoListResponse(const std::optional<SessionStore>& store, const QString& id) {
    const QString folder = folderOf(store, id);
    if (folder.isEmpty())
        return notFound(QStringLiteral("esa sesión"));
    const auto opened = store->load(folder, false);
    const auto sync = SyncSidecar::load(folder);
    if (!opened || !sync)
        return errorResponse(QHttpServerResponder::StatusCode::InternalServerError,
                             QStringLiteral("no se pudo leer la sesión"));
    const QVector<Photo> photos = opened->session.photos();
    QSet<QString> hasJpeg;
    for (const Photo& photo : photos)
        if (!RawPreview::isRawFile(photo.file)) hasJpeg.insert(twinKey(photo.file));

    QHash<QString, int> orderOf;  // el par toma el orden de la primera que llegó
    for (int i = 0; i < photos.size(); ++i) {
        const QString key = twinKey(photos[i].file);
        orderOf.insert(key, std::min(orderOf.value(key, i), i));
    }
    QVector<Photo> shown;
    for (const Photo& photo : photos) {
        const QString photoId = sync->photoId(photo.file);
        if (photoId.isEmpty() || sync->isDeleted(photoId)
            || (RawPreview::isRawFile(photo.file) && hasJpeg.contains(twinKey(photo.file))))
            continue;
        shown.append(photo);
    }
    // Las cabeceras se leen en paralelo: con mil fotos, una a una pasa de 30 ms.
    const QList<QSize> sizes = QtConcurrent::blockingMapped(shown, [&](const Photo& photo) {
        return Thumbnailer::displaySize(opened->photoPath(photo.file)).value_or(QSize(0, 0));
    });
    QJsonArray list;
    for (qsizetype i = 0; i < shown.size(); ++i)
        list.append(QJsonObject{{QStringLiteral("name"), shown[i].file},
                                {QStringLiteral("photoId"), sync->photoId(shown[i].file)},
                                {QStringLiteral("order"), orderOf.value(twinKey(shown[i].file))},
                                {QStringLiteral("width"), sizes[i].width()},
                                {QStringLiteral("height"), sizes[i].height()}});
    return QHttpServerResponse(list);
}

/// Vista previa JPEG de una foto de la sesión, buscada por su photoId en sync.json
/// (nunca se usa como ruta). Otro tamaño: 400; sesión o foto desconocidas: 404.
QHttpServerResponse previewResponse(const std::optional<SessionStore>& store, const QString& id,
                                    const QString& photoId, int size) {
    if (!PreviewStore::isAllowedSize(size))
        return errorResponse(QHttpServerResponder::StatusCode::BadRequest,
                             QStringLiteral("tamaño no admitido: 1024 o 2048"));
    const QString folder = folderOf(store, id);
    if (folder.isEmpty())
        return notFound(QStringLiteral("esa sesión"));
    const auto opened = store->load(folder, false);
    const auto sync = SyncSidecar::load(folder);
    if (!opened || !sync || !PreviewStore::isSafePhotoId(photoId) || sync->isDeleted(photoId))
        return notFound(QStringLiteral("esa foto"));
    const QVector<Photo> photos = opened->session.photos();
    const auto photo = std::ranges::find_if(
        photos, [&](const Photo& p) { return sync->photoId(p.file) == photoId; });
    if (photo == photos.end())
        return notFound(QStringLiteral("esa foto"));
    const auto preview = PreviewStore::get(folder, opened->photoPath(photo->file), photoId, size);
    if (!preview) {
        // El detalle lleva rutas del disco: solo al registro local, nunca en la respuesta.
        qCWarning(lcSession) << "no se pudo hacer la vista previa" << photoId << ":" << preview.error();
        return errorResponse(QHttpServerResponder::StatusCode::InternalServerError,
                             QStringLiteral("no se pudo hacer la vista previa"));
    }
    return QHttpServerResponse(QByteArrayLiteral("image/jpeg"), preview->jpeg);
}

}  // namespace

PeerServer::PeerServer(QObject* parent)
    : QObject(parent) {}

PeerServer::~PeerServer() = default;

bool PeerServer::isAuthorized(const QHttpServerRequest& request, const QString& key) {
    const QByteArray header = request.headers().value(QHttpHeaders::WellKnownHeader::Authorization).toByteArray();
    if (!header.startsWith(kBearer))
        return false;
    return StudioKey::matches(QString::fromUtf8(header.mid(kBearer.size())).trimmed(), key);
}

Status PeerServer::start(const QHostAddress& address, const QString& studioKey, quint16 port) {
    stop();
    if (!isAllowedAddress(address))
        return fail(tr("El servicio de puesto solo escucha en la dirección de Tailscale, no en %1.")
                        .arg(address.toString()));
    if (!StudioKey::isValid(studioKey))
        return fail(tr("Falta la clave del estudio o no es válida."));

    auto http = std::make_unique<QHttpServer>();
    http->setConfiguration(configuration());
    const QString key = StudioKey::normalize(studioKey);
    key_ = key;
    addRoutes(*http);
    http->setMissingHandler(http.get(), [key](const QHttpServerRequest& request,
                                              QHttpServerResponder& responder) {
        responder.sendResponse(isAuthorized(request, key)
                                   ? errorResponse(QHttpServerResponder::StatusCode::NotFound,
                                                   QStringLiteral("no existe"))
                                   : unauthorized());
    });

    auto* tcp = new QTcpServer(http.get());
    if (!tcp->listen(address, port)) {
        key_.clear();
        return fail(tr("No se pudo escuchar en %1:%2: %3")
                        .arg(address.toString(), QString::number(port), tcp->errorString()));
    }
    if (!http->bind(tcp)) {
        key_.clear();
        return fail(tr("No se pudo arrancar el servicio de puesto."));
    }

    address_ = address;
    port_ = tcp->serverPort();
    http_ = std::move(http);
    return {};
}

void PeerServer::addRoutes(QHttpServer& http) {
    // Cada ruta comprueba la clave antes de nada; sin ella, 401.
    http.route(QStringLiteral("/peer/v1/hello"), QHttpServerRequest::Method::Get, this,
               [this](const QHttpServerRequest& request) {
                   return isAuthorized(request, key_) ? hello() : unauthorized();
               });
    // Leer las sesiones toca el disco: fuera del hilo de la interfaz.
    http.route(QStringLiteral("/peer/v1/sessions"), QHttpServerRequest::Method::Get, this,
               [this](const QHttpServerRequest& request) -> QFuture<QHttpServerResponse> {
                   if (!isAuthorized(request, key_))
                       return QtFuture::makeReadyValueFuture(unauthorized());
                   return QtConcurrent::run([store = store_] { return sessionsResponse(store); });
               });
    http.route(QStringLiteral("/peer/v1/sessions/<arg>"), QHttpServerRequest::Method::Get, this,
               [this](const QString& id, const QHttpServerRequest& request) -> QFuture<QHttpServerResponse> {
                   if (!isAuthorized(request, key_))
                       return QtFuture::makeReadyValueFuture(unauthorized());
                   return QtConcurrent::run([store = store_, id, hashes = hashes_] {
                       return sessionDetail(store, id, hashes);
                   });
               });
    // Marcas de otro puesto: se validan aquí y las mezcla quien tenga la sesión.
    http.route(QStringLiteral("/peer/v1/sessions/<arg>/changes"), QHttpServerRequest::Method::Post, this,
               [this](const QString& id, const QHttpServerRequest& request) {
                   if (!isAuthorized(request, key_)) return unauthorized();
                   if (!isSessionId(id))
                       return errorResponse(QHttpServerResponder::StatusCode::NotFound,
                                            QStringLiteral("sesión desconocida"));
                   auto changes = parseChanges(request.body());
                   if (!changes)
                       return errorResponse(QHttpServerResponder::StatusCode::BadRequest,
                                            changes.error());
                   emit changesReceived(id, changes->registers, changes->device);
                   return QHttpServerResponse(QHttpServerResponder::StatusCode::Accepted);
               });
    // «Pasar sesión»: el otro puesto ya la cerró; aquí solo se ofrece abrirla.
    http.route(QStringLiteral("/peer/v1/handoff"), QHttpServerRequest::Method::Post, this,
               [this](const QHttpServerRequest& request) {
                   if (!isAuthorized(request, key_)) return unauthorized();
                   auto handoff = parseHandoff(request.body());
                   if (!handoff)
                       return errorResponse(QHttpServerResponder::StatusCode::BadRequest,
                                            handoff.error());
                   emit handoffReceived(handoff->sessionId, handoff->from);
                   return QHttpServerResponse(QHttpServerResponder::StatusCode::Accepted);
               });
    // Vecinos: los sabe el controlador de este hilo, así que se leen aquí mismo.
    http.route(QStringLiteral("/peer/v1/peers"), QHttpServerRequest::Method::Get, this,
               [this](const QHttpServerRequest& request) {
                   return isAuthorized(request, key_) ? peersResponse() : unauthorized();
               });
    // Perfiles: viven en los ajustes de este hilo, así que se leen aquí mismo.
    http.route(QStringLiteral("/peer/v1/profiles"), QHttpServerRequest::Method::Get, this,
               [this](const QHttpServerRequest& request) {
                   return isAuthorized(request, key_) ? profilesResponse() : unauthorized();
               });
    http.route(QStringLiteral("/peer/v1/profiles/<arg>"), QHttpServerRequest::Method::Get, this,
               [this](const QString& id, const QHttpServerRequest& request) {
                   return isAuthorized(request, key_) ? profileFileResponse(id) : unauthorized();
               });
    http.route(QStringLiteral("/peer/v1/sessions/<arg>/photos/<arg>"), QHttpServerRequest::Method::Get, this,
               [this](const QString& id, const QString& name,
                      const QHttpServerRequest& request) -> QFuture<QHttpServerResponse> {
                   if (!isAuthorized(request, key_))
                       return QtFuture::makeReadyValueFuture(unauthorized());
                   const QByteArray range =
                       request.headers().value(QHttpHeaders::WellKnownHeader::Range).toByteArray();
                   return QtConcurrent::run([store = store_, id, name, range] {
                       return photoResponse(store, id, name, range);
                   });
               });
    http.route(QStringLiteral("/peer/v1/sessions/<arg>/photo-list"), QHttpServerRequest::Method::Get, this,
               [this](const QString& id, const QHttpServerRequest& request) -> QFuture<QHttpServerResponse> {
                   if (!isAuthorized(request, key_))
                       return QtFuture::makeReadyValueFuture(unauthorized());
                   return QtConcurrent::run([store = store_, id] { return photoListResponse(store, id); });
               });
    // Vistas previas para el móvil: decodificar y codificar, fuera del hilo del servidor.
    http.route(QStringLiteral("/peer/v1/sessions/<arg>/previews/<arg>"), QHttpServerRequest::Method::Get, this,
               [this](const QString& id, const QString& photoId,
                      const QHttpServerRequest& request) -> QFuture<QHttpServerResponse> {
                   if (!isAuthorized(request, key_))
                       return QtFuture::makeReadyValueFuture(unauthorized());
                   bool ok = false;
                   const int size = request.query().queryItemValue(QStringLiteral("size")).toInt(&ok);
                   return QtConcurrent::run([store = store_, id, photoId, size = ok ? size : 0] {
                       return previewResponse(store, id, photoId, size);
                   });
               });
}

namespace {

/// `device` opcional de `POST …/changes`; ausente da un PeerDevice vacío.
Result<PeerDevice> parseDevice(const QJsonValue& value) {
    if (value.isUndefined()) return PeerDevice{};
    if (!value.isObject()) return fail(QStringLiteral("el dispositivo no es un objeto"));
    const QJsonObject object = value.toObject();
    const QString id = object.value(QStringLiteral("id")).toString();
    const QString name = object.value(QStringLiteral("name")).toString().trimmed();
    const QString mode = object.value(QStringLiteral("mode")).toString();
    if (QUuid::fromString(id).isNull()) return fail(QStringLiteral("el dispositivo no tiene un id válido"));
    // Sin caracteres de control ni de formato (saltos, marcas bidi): el nombre se ve en Captura.
    const bool hidden = std::ranges::any_of(name, [](QChar c) {
        return c.category() == QChar::Other_Control || c.category() == QChar::Other_Format;
    });
    if (name.isEmpty() || name.size() > PeerDevice::kMaxNameLength || hidden)
        return fail(QStringLiteral("el nombre del dispositivo no es válido"));
    if (mode != QLatin1String("client") && mode != QLatin1String("photographer"))
        return fail(QStringLiteral("el modo del dispositivo no es válido"));
    return PeerDevice{id, name, mode};
}

}  // namespace

Result<PeerChanges> PeerServer::parseChanges(const QByteArray& body) {
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(body, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject())
        return fail(QStringLiteral("el cuerpo no es un objeto JSON"));
    const QJsonValue registers = doc.object().value(QStringLiteral("registers"));
    if (!registers.isObject()) return fail(QStringLiteral("faltan los registros"));
    for (const QJsonValue& reg : registers.toObject())
        if (!reg.isObject()) return fail(QStringLiteral("un registro no es un objeto"));
    auto device = parseDevice(doc.object().value(QStringLiteral("device")));
    if (!device) return fail(device.error());
    return PeerChanges{registers.toObject(), std::move(*device)};
}

Result<PeerHandoff> PeerServer::parseHandoff(const QByteArray& body) {
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(body, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject())
        return fail(QStringLiteral("el cuerpo no es un objeto JSON"));
    const QJsonObject object = doc.object();
    const QString sessionId = object.value(QStringLiteral("sessionId")).toString();
    if (!isSessionId(sessionId)) return fail(QStringLiteral("la sesión no tiene un id válido"));
    const QString from = object.value(QStringLiteral("from")).toString();
    if (QUuid::fromString(from).isNull()) return fail(QStringLiteral("el puesto no tiene un id válido"));
    return PeerHandoff{sessionId, from};
}

QHttpServerResponse PeerServer::hello() const {
    return QHttpServerResponse(QJsonObject{
        {QStringLiteral("stationId"), station_.stationId},
        {QStringLiteral("name"), station_.name},
        {QStringLiteral("color"), station_.color},
        {QStringLiteral("version"), station_.version},
        {QStringLiteral("protocol"), station_.protocol},
        {QStringLiteral("features"), QJsonArray{QStringLiteral("mobile")}},
    });
}

QHttpServerResponse PeerServer::profilesResponse() const {
    QJsonArray list;
    if (profileList_)
        for (const PeerProfile& profile : profileList_())
            list.append(QJsonObject{{QStringLiteral("id"), profile.id},
                                    {QStringLiteral("name"), profile.name}});
    return QHttpServerResponse(QJsonObject{{QStringLiteral("profiles"), list}});
}

QHttpServerResponse PeerServer::peersResponse() const {
    const auto toJson = [](const PeerListing& peer) {
        return QJsonObject{{QStringLiteral("stationId"), peer.stationId},
                           {QStringLiteral("name"), peer.name},
                           {QStringLiteral("host"), peer.host},
                           {QStringLiteral("address"), peer.address},
                           {QStringLiteral("port"), peer.port},
                           {QStringLiteral("color"), peer.color}};
    };
    QJsonArray list{toJson({station_.stationId, station_.name, QSysInfo::machineHostName(),
                            address_.toString(), port_, station_.color})};
    if (peerList_)
        for (const PeerListing& peer : peerList_())
            if (peer.stationId != station_.stationId) list.append(toJson(peer));
    return QHttpServerResponse(QJsonObject{{QStringLiteral("peers"), list}});
}

QHttpServerResponse PeerServer::profileFileResponse(const QString& id) const {
    // Los perfiles se piden por UUID, como las sesiones.
    const std::optional<QByteArray> file =
        isSessionId(id) && profileFile_ ? profileFile_(id) : std::nullopt;
    if (!file)
        return errorResponse(QHttpServerResponder::StatusCode::NotFound, QStringLiteral("perfil desconocido"));
    return QHttpServerResponse(QByteArrayLiteral("application/json"), *file);
}

void PeerServer::stop() {
    http_.reset();
    key_.clear();
    address_ = QHostAddress();
    port_ = 0;
}

bool PeerServer::isListening() const {
    return http_ != nullptr;
}

QHostAddress PeerServer::address() const {
    return address_;
}

quint16 PeerServer::port() const {
    return port_;
}

}  // namespace tetherstudio
