#pragma once

#include <QString>

namespace tetherstudio {

/// Error de cámara traducido desde un código `GP_ERROR_*` de libgphoto2. Es lo
/// único que cruza la frontera C: el resto de la app no ve códigos crudos.
struct CameraError {
    enum class Kind {
        Unknown,
        NoCamera,      ///< no hay cámara conectada
        Disconnected,  ///< la cámara desapareció del bus
        Claimed,       ///< otro proceso tiene la cámara (ptpcamerad, gvfs…)
        Busy,          ///< la cámara está ocupada; se puede reintentar
        Timeout,       ///< no respondió a tiempo
        Io,            ///< error de E/S en la transferencia
        NotSupported,  ///< la cámara o el modo no admiten la operación
        PhotoLost,     ///< una foto no se pudo descargar: se avisa siempre
        Link,          ///< aviso de conexión: deja de valer cuando la cámara vuelve
    };

    Kind kind = Kind::Unknown;
    int code = 0;
    QString message;  ///< qué falló, con el código
    QString hint;     ///< qué puede hacer el usuario

    static CameraError fromGphoto(int code, const QString& operation);
    static CameraError make(Kind kind, const QString& message, const QString& hint = {});
    /// Fallo al abrir la cámara, explicado según el medio. Conserva código y clase.
    static CameraError forConnect(int code, bool wifi);
    static bool isError(int code) { return code < 0; }

    /// Hace falta cerrar y volver a abrir la cámara para seguir.
    bool needsReconnect() const;
    QString toString() const;
};

}  // namespace tetherstudio
