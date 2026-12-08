#pragma once

#include <QHostAddress>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QVector>

#include "core/util/Result.h"

class QProcess;

namespace tetherstudio {

/// La red Tailscale vista desde este equipo: su dirección (donde escucha el
/// protocolo de puesto) y los vecinos conectados.
struct Tailnet {
    struct Peer {
        QString name;  ///< nombre corto de MagicDNS
        QString label;
        QString os;
        QHostAddress address;  ///< IPv4 en 100.64.0.0/10
    };
    QHostAddress selfAddress;
    QString selfName;
    QVector<Peer> peers;  ///< solo los conectados, con dirección del rango, por nombre
};

/// Lee «tailscale status --json» con la misma herramienta que Taildrop. Todo es
/// asíncrono y con tiempo máximo: nunca bloquea la interfaz.
class TailnetPeers : public QObject {
    Q_OBJECT
public:
    /// `cli` vacío: la busca como Taildrop (TETHERSTUDIO_TAILSCALE, PATH, la app).
    explicit TailnetPeers(QString cli = {}, QObject* parent = nullptr);
    ~TailnetPeers() override;

    /// ¿Está en 100.64.0.0/10, el rango de Tailscale?
    static bool isTailnetAddress(const QHostAddress& address);
    /// Error si la respuesta no se entiende, Tailscale está parado o no hay IP propia.
    static Result<Tailnet> parse(const QByteArray& json);

    /// Lo último que se leyó bien; vacío tras un error.
    const Tailnet& tailnet() const { return tailnet_; }
    void refresh();

signals:
    /// `error` vacío si se pudo leer.
    void updated(const QString& error);

private:
    void finish(Tailnet tailnet, const QString& error);

    QString cli_;
    Tailnet tailnet_;
    QPointer<QProcess> proc_;
};

}  // namespace tetherstudio
