#pragma once

#include <QDateTime>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>
#include <QVector>

class QNetworkAccessManager;
class QTimer;
class QUdpSocket;

namespace tetherstudio {

/// Cámara encontrada en la red local.
struct NetworkCamera {
    QString ip;
    QString name;  ///< friendlyName de UPnP, p. ej. «ILCE-7C»
    QString manufacturer;
    QDateTime lastSeen;
    QString udn;  ///< «uuid:…» del anuncio o de la descripción UPnP
    QString mac;  ///< de la tabla de vecinos del sistema; vacía hasta leerla
};

/// Busca cámaras en la red local con SSDP (UPnP Device Architecture 1.1):
/// pregunta «M-SEARCH» cada pocos segundos, escucha los avisos NOTIFY y lee la
/// descripción UPnP de quien parece una cámara. Solo estándares públicos; ver
/// docs/f5/INFORME.md. Las cámaras que dejan de contestar salen de la lista.
class NetworkDiscovery : public QObject {
    Q_OBJECT
public:
    explicit NetworkDiscovery(QObject* parent = nullptr);
    ~NetworkDiscovery() override;

    void start();
    /// «Buscar otra vez»: olvida lo visto y pregunta ya.
    void rescan();
    void stop();
    bool running() const { return running_; }

    QVector<NetworkCamera> cameras() const;

    // Partes puras, públicas para las pruebas -----------------------------
    struct Announcement {
        QString server;
        QString searchTarget;  ///< ST o NT
        QString location;
        QString usn;  ///< «uuid:…::urn:…»
    };
    static Announcement parseSsdp(const QByteArray& message);
    /// Una cámara se anuncia como servicio o dispositivo de «imagen digital».
    static bool looksLikeCamera(const Announcement& a);
    struct Description {
        QString friendlyName;
        QString manufacturer;
        QString modelName;
        QString udn;
    };
    static Description parseDescription(const QByteArray& xml);

    /// Registra un anuncio ya interpretado (lo usa la red y las pruebas).
    void ingest(const QString& ip, const Announcement& a, const QDateTime& now);
    void describe(const QString& ip, const Description& d);
    /// Anota la MAC de una cámara de la lista (la lee el sistema; las pruebas la dan).
    void setMac(const QString& ip, const QString& mac);
    /// Quita las que no se ven desde hace `maxAgeSecs`.
    void expire(const QDateTime& now, int maxAgeSecs = kForgetAfterSecs);

    static constexpr int kSearchEveryMs = 4000;
    static constexpr int kForgetAfterSecs = 20;

signals:
    void camerasChanged();

private:
    void search();
    void readSearchReplies();
    void readNotifies();
    void handle(const QString& ip, const QByteArray& data);
    void fetchDescription(const QString& ip, const QString& location);
    /// Pide al sistema la MAC de `ip` (arp / ip neigh), sin bloquear.
    void lookupMac(const QString& ip);

    QHash<QString, NetworkCamera> cameras_;  ///< por IP
    QHash<QString, QString> described_;      ///< IP → LOCATION ya leída
    QSet<QString> macLookups_;               ///< IP con la consulta de MAC en marcha
    QUdpSocket* searchSocket_ = nullptr;
    QUdpSocket* notifySocket_ = nullptr;
    QTimer* timer_ = nullptr;
    QNetworkAccessManager* http_ = nullptr;
    bool running_ = false;
};

}  // namespace tetherstudio
