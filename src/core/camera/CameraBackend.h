#pragma once

#include <optional>

#include <QByteArray>
#include <QDateTime>
#include <QString>
#include <QVector>
#include <expected>

#include "core/camera/CameraError.h"

namespace tetherstudio {

template <typename T>
using CameraResult = std::expected<T, CameraError>;

inline std::unexpected<CameraError> cameraFail(CameraError error) {
    return std::unexpected<CameraError>(std::move(error));
}

struct CameraInfo {
    QString model;
    QString port;
};

/// Una foto ya descargada de la cámara, todavía en memoria.
struct IncomingPhoto {
    QString name;  ///< nombre propuesto por la cámara (DSC09110.JPG)
    QByteArray data;
    QDateTime capturedAt;
};

/// Qué se hace al abrir con las fotos que ya esperan en la cámara.
enum class OpenMode {
    Fresh,    ///< conexión nueva: lo disparado antes no se importa
    Recover,  ///< vuelve tras un corte: lo disparado mientras tanto entra
};

/// Lo que la cámara cuenta de sí misma; -1 = no lo da.
struct CameraPower {
    int battery = -1;    ///< porcentaje
    int shotsLeft = -1;  ///< disparos que caben en la tarjeta
    bool operator==(const CameraPower&) const = default;
};

/// Origen de fotos. La API es **bloqueante** y se usa solo desde el hilo de
/// cámara (CameraWorker). Ninguna implementación habla con la interfaz.
class CameraBackend {
public:
    virtual ~CameraBackend() = default;

    virtual QString name() const = 0;
    virtual CameraResult<QVector<CameraInfo>> detect() = 0;
    /// Abre la cámara indicada, o la primera disponible si `target` está vacío.
    virtual CameraResult<CameraInfo> open(const CameraInfo& target = {},
                                          OpenMode mode = OpenMode::Fresh) = 0;
    virtual void close() = 0;
    virtual bool isOpen() const = 0;

    /// Espera hasta `timeoutMs` a que pase algo. Devuelve las fotos nuevas
    /// (puede ser una lista vacía).
    virtual CameraResult<QVector<IncomingPhoto>> poll(int timeoutMs) = 0;

    /// Fotos ya sacadas de la cámara que aún no entregó poll(). Se piden antes de
    /// cerrar para que no se pierdan.
    virtual QVector<IncomingPhoto> takeBuffered() { return {}; }

    /// Reinicia el enlace con la cámara que no contesta al abrir, como si se
    /// desenchufara el cable. Devuelve true si lo hizo. Por defecto no se puede.
    virtual bool resetLink() { return false; }

    /// La hora del reloj de la cámara, si la da (PTP DateTime). Por defecto, no.
    virtual std::optional<QDateTime> clock() { return std::nullopt; }

    /// Batería y tarjeta, si la cámara las da. Por defecto, nada.
    virtual CameraPower power() { return {}; }

    virtual bool supportsCapture() const = 0;
    /// Dispara desde el ordenador y devuelve la foto resultante.
    virtual CameraResult<IncomingPhoto> capture() = 0;
};

}  // namespace tetherstudio
