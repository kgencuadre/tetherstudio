#pragma once

#include <QObject>
#include <QSettings>
#include <QVariantList>

#include "core/network/Taildrop.h"

namespace tetherstudio {

/// Taildrop para la interfaz (CAP-73): equipo recordado, lista de equipos y
/// estado del envío. Estados: "" (en reposo), "listing", "sending", "sent",
/// "offline", "missing" (Tailscale no instalado) y "error".
class TaildropController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString device READ device WRITE setDevice NOTIFY changed)
    Q_PROPERTY(QVariantList devices READ devices NOTIFY changed)
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(QString detail READ detail NOTIFY changed)
public:
    TaildropController(QSettings* settings, QObject* parent = nullptr);

    QString device() const;
    /// Devuelve false (y no guarda) si el nombre no es válido.
    Q_INVOKABLE bool setDevice(const QString& name);
    QVariantList devices() const { return devices_; }
    QString state() const { return state_; }
    QString detail() const { return detail_; }

    Q_INVOKABLE void listDevices();
    /// Olvida el resultado del último envío («enviado», «apagado»…).
    Q_INVOKABLE void clearResult();
    /// Envía `text` como «<fileName>.txt» al equipo recordado.
    Q_INVOKABLE void send(const QString& text, const QString& fileName);

signals:
    void changed();

private:
    void setState(const QString& state, const QString& detail = {});
    Taildrop& drop();

    QSettings* settings_;
    std::unique_ptr<Taildrop> drop_;  ///< se crea al usarse: busca la herramienta entonces
    QVariantList devices_;
    QString state_;
    QString detail_;
};

}  // namespace tetherstudio
