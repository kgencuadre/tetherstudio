#include "core/camera/CameraError.h"

#include <gphoto2/gphoto2-port-result.h>
#include <gphoto2/gphoto2-result.h>

namespace tetherstudio {

namespace {

CameraError::Kind classify(int code) {
    switch (code) {
        case GP_ERROR_MODEL_NOT_FOUND: return CameraError::Kind::NoCamera;
        case GP_ERROR_IO_USB_FIND: return CameraError::Kind::Disconnected;
        case GP_ERROR_IO_USB_CLAIM:
        case GP_ERROR_IO_LOCK: return CameraError::Kind::Claimed;
        case GP_ERROR_CAMERA_BUSY: return CameraError::Kind::Busy;
        case GP_ERROR_TIMEOUT: return CameraError::Kind::Timeout;
        case GP_ERROR_IO:
        case GP_ERROR_IO_READ:
        case GP_ERROR_IO_WRITE: return CameraError::Kind::Io;
        case GP_ERROR_NOT_SUPPORTED: return CameraError::Kind::NotSupported;
        default: return CameraError::Kind::Unknown;
    }
}

QString hintFor(CameraError::Kind kind) {
    switch (kind) {
        case CameraError::Kind::NoCamera:
            return QStringLiteral("Conecta la cámara por USB y activa «PC Remote».");
        case CameraError::Kind::Disconnected:
            return QStringLiteral("Se desconectó la cámara. Revisa el cable y la batería.");
        case CameraError::Kind::Claimed:
#ifdef Q_OS_MACOS
            return QStringLiteral(
                "Otra app tiene la cámara (Fotos, Captura de Imagen o ptpcamerad). Ciérralas y "
                "vuelve a conectar.");
#elif defined(Q_OS_WIN)
            return QStringLiteral(
                "Otra app tiene la cámara o Windows no usa el controlador WinUSB para ella. Cierra "
                "Imaging Edge u otras apps de fotos; si sigue, abre zadig.exe en la carpeta de "
                "Reveluz Capture y sigue COMO-INSTALAR-USB.txt.");
#else
            return QStringLiteral(
                "Otra app tiene la cámara (gvfs o un gestor de fotos) o falta permiso: cierra "
                "esa app o instala la regla udev 60-tetherstudio.rules que viene con "
                "Reveluz Capture.");
#endif
        case CameraError::Kind::Busy:
            return QStringLiteral("La cámara está ocupada. Espera un momento.");
        case CameraError::Kind::Timeout:
            return QStringLiteral("La cámara no respondió. Si persiste, apágala y enciéndela.");
        case CameraError::Kind::Io:
            return QStringLiteral(
                "Falló la transferencia. Si disparas desde el ordenador, comprueba que la cámara "
                "pueda enfocar.");
        case CameraError::Kind::NotSupported:
            return QStringLiteral("La cámara no admite esta operación en el modo actual.");
        case CameraError::Kind::PhotoLost:
            return QStringLiteral("La foto sigue en la tarjeta de la cámara; impórtala desde ahí.");
        case CameraError::Kind::Link:
        case CameraError::Kind::Unknown: return {};
    }
    return {};
}

}  // namespace

CameraError CameraError::fromGphoto(int code, const QString& operation) {
    CameraError e;
    e.code = code;
    e.kind = classify(code);
    e.message = QStringLiteral("%1: %2 (%3)")
                    .arg(operation, QString::fromUtf8(gp_result_as_string(code)))
                    .arg(code);
    e.hint = hintFor(e.kind);
    return e;
}

CameraError CameraError::make(Kind kind, const QString& message, const QString& hint) {
    CameraError e;
    e.kind = kind;
    e.message = message;
    e.hint = hint.isEmpty() ? hintFor(kind) : hint;
    return e;
}

CameraError CameraError::forConnect(int code, bool wifi) {
    CameraError e = fromGphoto(code, QStringLiteral("conectar"));
    // Otra app tiene la cámara: la pista de siempre ya dice qué hacer.
    if (e.kind == Kind::Claimed) return e;
    if (wifi) {
        e.message = QStringLiteral("La cámara no responde por Wi-Fi");
        e.hint = QStringLiteral(
            "Comprueba que esté encendida, en «PC Remote» y en la misma Wi-Fi. Si lo pide, "
            "acepta la conexión en su pantalla.");
    } else if (e.kind != Kind::NoCamera) {
        e.message = QStringLiteral("No se pudo abrir la cámara por USB");
        e.hint = QStringLiteral("Apágala y enciéndela, o prueba otro cable.");
    }
    return e;
}

bool CameraError::needsReconnect() const {
    return kind == Kind::NoCamera || kind == Kind::Disconnected || kind == Kind::Claimed;
}

QString CameraError::toString() const {
    return hint.isEmpty() ? message : message + QStringLiteral(" · ") + hint;
}

}  // namespace tetherstudio
