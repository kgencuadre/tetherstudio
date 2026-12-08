#pragma once

#include <QDateTime>
#include <QNetworkRequest>
#include <QHostAddress>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QVector>

#include <functional>
#include <initializer_list>
#include <memory>

#include "core/network/PeerProtocol.h"
#include "core/session/SessionStore.h"
#include "core/session/SyncSidecar.h"
#include "core/util/Result.h"

class QFile;
class QNetworkAccessManager;
class QNetworkReply;

namespace tetherstudio {

/// Una sesión de la lista de otro puesto (`GET /peer/v1/sessions`).
struct PeerSession {
    QString id;
    QString name;
    QDateTime createdAt;
    int photoCount = 0;
    QString profileId;
};

/// Una foto que otro puesto ofrece para copiar.
struct PeerFile {
    QString name;  ///< nombre seguro dentro de la carpeta de la sesión
    qint64 size = 0;
    QString sha256;  ///< 64 cifras hexadecimales en minúsculas
};

/// Detalle de una sesión de otro puesto (`GET /peer/v1/sessions/{id}`).
struct PeerSessionDetail {
    QJsonObject session;  ///< session.json tal cual; su id es el pedido
    QJsonObject sync;     ///< sync.json, vacío si el otro no lo tiene
    QVector<PeerFile> files;
};

/// Cliente del protocolo de puesto. Todo es asíncrono: cada petición contesta
/// una vez, siempre más tarde (nunca dentro de la llamada), con su resultado o
/// un error listo para mostrar. Solo habla con direcciones Tailscale o el bucle
/// local, con tiempo máximo y tope de tamaño; lo que el otro puesto conteste se
/// valida antes de usarlo, como si viniera de un extraño.
class PeerClient : public QObject {
    Q_OBJECT

public:
    template <typename T>
    using Done = std::function<void(Result<T>)>;

    static constexpr int kTimeoutMs = 10'000;
    /// El detalle lleva session.json y sync.json enteros más la lista de fotos.
    static constexpr qint64 kMaxJsonBytes =
        SessionStore::kMaxManifestBytes + SyncSidecar::kMaxBytes + 8LL * 1024 * 1024;

    PeerClient(QHostAddress address, const QString& studioKey, quint16 port = PeerProtocol::kPort,
               QObject* parent = nullptr);
    ~PeerClient() override;

    /// Tiempo máximo sin recibir nada en una petición.
    void setTimeout(int ms) { timeoutMs_ = ms; }

    void hello(Done<PeerStation> done);
    void sessions(Done<QVector<PeerSession>> done);
    void sessionDetail(const QString& id, Done<PeerSessionDetail> done);
    /// Perfiles que ofrece el otro puesto.
    void profiles(Done<QVector<PeerProfile>> done);
    /// Este puesto y los que ve en línea (`GET /peers`), para el móvil.
    void peers(Done<QVector<PeerListing>> done);
    /// El archivo `.tetherprofile` del perfil `id` (un UUID), tal cual; lo valida quien lo importa.
    void profileFile(const QString& id, Done<QByteArray> done);
    /// Manda las elegidas y estrellas (registros de sync.json) de la sesión `id`.
    void postChanges(const QString& id, const QJsonObject& registers, Done<void> done);
    /// «Pasar sesión»: avisa de que la sesión `sessionId` se cerró en el puesto `from`.
    void postHandoff(const QString& sessionId, const QString& from, Done<void> done);

    /// Copia una foto de la sesión `sessionId` a `destDir`: primero a
    /// `destDir/name.part`, reanudando lo que ya haya ahí; comprueba el tamaño y la
    /// huella y la renombra sin pisar ninguna (`A.JPG` ocupado → `A-2.JPG`).
    /// Entrega la ruta final. Si se corta, el .part queda para reanudar; si llega
    /// mal (huella, tamaño), se borra.
    void downloadPhoto(const QString& sessionId, const PeerFile& file, const QString& destDir,
                       Done<QString> done);

    static Result<PeerStation> parseHello(const QByteArray& body);
    static Result<QVector<PeerSession>> parseSessions(const QByteArray& body);
    static Result<QVector<PeerProfile>> parseProfiles(const QByteArray& body);
    static Result<QVector<PeerListing>> parsePeers(const QByteArray& body);
    /// `id`: el que se pidió; un detalle de otra sesión es un error.
    static Result<PeerSessionDetail> parseDetail(const QByteArray& body, const QString& id);

private:
    struct Download;

    /// La petición a `path` del otro puesto; error si su dirección no es de Tailscale.
    Result<QNetworkRequest> requestFor(const QString& path) const;
    /// Pide `path` y entrega el cuerpo de un 200; cualquier otra cosa es un error.
    void getJson(const QString& path, Done<QByteArray> done);
    /// Entrega el error más tarde, como si hubiera ido por la red.
    template <typename T>
    void failLater(Done<T> done, const QString& message) {
        QMetaObject::invokeMethod(
            this, [done = std::move(done), message] { done(fail(message)); }, Qt::QueuedConnection);
    }
    /// Error si la respuesta no es una de `okStatuses` o no llegó entera.
    static Status checkReply(QNetworkReply& reply, bool tooBig, std::initializer_list<int> okStatuses);
    static Result<QByteArray> bodyOf(QNetworkReply& reply, bool tooBig);

    void startDownload(const std::shared_ptr<Download>& download, QNetworkRequest request);
    /// Al llegar las cabeceras: abre el .part para seguir (206) o desde cero (200).
    static void openPart(Download& download, QNetworkReply& reply);
    static void writePart(Download& download, QNetworkReply& reply);
    void finishDownload(const std::shared_ptr<Download>& download, QNetworkReply& reply);
    /// Comprueba tamaño y huella del .part en otro hilo y lo renombra.
    void verifyAndRename(const std::shared_ptr<Download>& download);

    QNetworkAccessManager* manager_;  ///< hijo: con él mueren las peticiones en curso
    QHostAddress address_;
    QString key_;
    quint16 port_;
    int timeoutMs_ = kTimeoutMs;
};

}  // namespace tetherstudio
