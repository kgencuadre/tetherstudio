#pragma once

#include <QHostAddress>
#include <QObject>
#include <QSet>
#include <QSettings>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

#include <memory>

#include "app/ShareController.h"
#include "core/network/PeerClient.h"
#include "core/network/PeerServer.h"

namespace tetherstudio {

class TailnetPeers;

/// Identidad de este equipo en el estudio (`App.station`): un id que no cambia
/// (firma los cambios de sync.json y `createdOn`), y un nombre y un color que el
/// usuario elige para reconocerlo. Lo leído de los ajustes se valida: un valor roto
/// vale lo de fábrica (nombre del sistema, color azul).
///
/// También lleva el estudio: con «Compartir con el estudio» ofrece sus sesiones por
/// el protocolo de puesto en su dirección Tailscale y pregunta `hello` a los vecinos
/// cada kPollMs para saber cuáles están en línea.
class StationController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString stationId READ stationId CONSTANT)
    Q_PROPERTY(QString name READ name WRITE setName NOTIFY changed)
    /// «#rrggbb».
    Q_PROPERTY(QString color READ color WRITE setColor NOTIFY changed)
    Q_PROPERTY(bool sharing READ sharing WRITE setSharing NOTIFY sharingChanged)
    /// Agrupada para leerla o dictarla.
    Q_PROPERTY(QString studioKey READ studioKey NOTIFY sharingChanged)
    /// "off", "on", "waiting" (sin Tailscale todavía) o "error"; el motivo, en shareDetail.
    Q_PROPERTY(QString shareState READ shareState NOTIFY sharingChanged)
    Q_PROPERTY(QString shareDetail READ shareDetail NOTIFY sharingChanged)
    /// Enlace para Selección (Android): tetherseleccion://conectar?…; vacío si no se comparte
    /// o Tailscale aún no dio nombre ni dirección. Va escrito y en mobileQr.
    Q_PROPERTY(QString mobileLink READ mobileLink NOTIFY sharingChanged)
    /// El mismo enlace en QR, como imagen PNG «data:»; vacío si no hay enlace.
    Q_PROPERTY(QString mobileQr READ mobileQr NOTIFY sharingChanged)
    /// «<puesto> tiene la versión X» si un vecino en línea tiene una más nueva; vacío si no.
    Q_PROPERTY(QString versionNotice READ versionNotice NOTIFY peersChanged)
    /// Vecinos: {name, host, online, color, detail, version, sessions}; cada sesión
    /// {id, name, date, photoCount, here} («here»: ya está en este puesto).
    Q_PROPERTY(QVariantList peers READ peers NOTIFY peersChanged)
    /// Copia en curso de una sesión de otro puesto (progreso y cancelar).
    Q_PROPERTY(tetherstudio::ShareController* share READ share CONSTANT)
    /// Sesión que otro puesto pasó a este: {sessionId, name, from, host}; vacío si no hay.
    Q_PROPERTY(QVariantMap handoff READ handoff NOTIFY handoffChanged)

public:
    static constexpr qsizetype kMaxNameLength = 40;
    static constexpr int kPollMs = 10'000;
    /// Menos que kPollMs: una consulta acaba antes de que empiece la siguiente.
    static constexpr int kHelloTimeoutMs = 5'000;
    /// Píxeles por módulo del QR de «Conectar un móvil».
    static constexpr int kMobileQrScale = 8;

    explicit StationController(QSettings* settings, QObject* parent = nullptr);
    ~StationController() override;

    QString stationId() const { return stationId_; }
    QString name() const;
    /// Sin espacios a los lados y a lo sumo kMaxNameLength letras; vacío no hace nada.
    void setName(const QString& name);
    QString color() const;
    /// Un color que Qt entienda; se guarda como «#rrggbb». Otro valor no hace nada.
    void setColor(const QString& color);

    bool sharing() const;
    void setSharing(bool on);
    QString studioKey() const { return key_; }
    /// Pone la clave de otro puesto. Falso, sin cambiar nada, si no es una clave.
    Q_INVOKABLE bool pasteKey(const QString& text);
    QString shareState() const { return shareState_; }
    QString shareDetail() const { return shareDetail_; }
    QString mobileLink() const;
    QString mobileQr() const;
    QVariantList peers() const;
    /// Módulo «Sesiones del estudio»: ver studioSessionList.
    Q_INVOKABLE QVariantList studioSessions(const QString& query, const QString& host) const;
    QString versionNotice() const;
    /// Consulta los vecinos ahora, sin esperar al siguiente turno.
    Q_INVOKABLE void refresh();

    ShareController* share() { return &share_; }
    /// Copia aquí la sesión `sessionId` del vecino `host` (el «host» de peers).
    /// Termina con share()->finished.
    Q_INVOKABLE void openRemote(const QString& host, const QString& sessionId);

    /// Copia aquí el perfil `profileId` del vecino `host`. Termina con
    /// share()->profileImported.
    Q_INVOKABLE void importProfile(const QString& host, const QString& profileId);

    /// «Pasar sesión»: avisa al vecino `host` de que `sessionId` se cerró aquí.
    /// Termina con share()->handedOff.
    void handOff(const QString& host, const QString& sessionId);
    QVariantMap handoff() const;
    /// Abre aquí la sesión pasada (la copia trae lo que falte) y deja de ofrecerla.
    Q_INVOKABLE void openHandoff();
    Q_INVOKABLE void dismissHandoff();

    /// Sesiones que se ofrecen a los demás puestos y donde se copian las de ellos.
    void setStore(const SessionStore& store);
    /// Perfiles que se ofrecen a los demás puestos y donde se importan los de ellos.
    void setProfiles(StudioProfiles* profiles, const QString& brandDir) {
        ShareController::offerProfiles(server_, profiles);
        share_.setProfiles(profiles, brandDir);
    }
    /// Modo prueba: escucha en el bucle local en `port` y los vecinos son esos
    /// puertos del bucle local, sin Tailscale.
    void useLocalTest(quint16 port, const QVector<quint16>& neighborPorts);

signals:
    void changed();
    void sharingChanged();
    void peersChanged();
    void handoffChanged();

private:
    struct Neighbor {
        QString host;  ///< nombre en Tailscale o «dirección:puerto»
        QHostAddress address;
        quint16 port = PeerServer::kPort;
        bool online = false;
        PeerStation station;  ///< lo que contestó en línea
        QString detail;       ///< por qué no está en línea
        QVector<PeerSession> sessions;
        QSet<QString> here;  ///< ids de sus sesiones que ya están en este puesto
    };

    void onHandoffReceived(const QString& sessionId, const QString& from);
    /// El vecino con ese stationId, si contestó en línea.
    const Neighbor* neighborOf(const QString& stationId) const;
    void setShareState(const QString& state, const QString& detail = {});
    PeerStation selfStation() const;
    /// Los vecinos en línea, para `GET /peer/v1/peers`.
    QVector<PeerListing> onlineListings() const;
    /// Escucha en `address` (o sigue si ya escuchaba ahí) y pregunta a `neighbors`.
    void serveAndPoll(const QHostAddress& address, QVector<Neighbor> neighbors);
    void onTailnetUpdated(const QString& error);
    void ask(qsizetype index);
    /// Los vecinos en línea y sus sesiones, para la copia continua.
    void updateFollowSources();
    void answer(qsizetype index, quint64 round, const Result<PeerStation>& hello);
    void answerSessions(qsizetype index, quint64 round, const Result<QVector<PeerSession>>& list);
    void stopSharing();

    QSettings* settings_;
    QString stationId_;
    QString key_;
    QString shareState_ = QStringLiteral("off");
    QString shareDetail_;
    PeerServer server_;
    ShareController share_;
    std::optional<SessionStore> store_;
    QTimer pollTimer_;
    std::unique_ptr<TailnetPeers> tailnet_;
    QVector<Neighbor> neighbors_;
    PeerHandoff handoff_;  ///< sessionId vacío: nada que ofrecer
    quint64 round_ = 0;  ///< las respuestas de una consulta anterior se ignoran
    struct LocalTest {
        quint16 port = 0;
        QVector<quint16> neighborPorts;
    };
    std::optional<LocalTest> localTest_;
};

}  // namespace tetherstudio
