#pragma once

#include <QElapsedTimer>
#include <array>
#include <optional>
#include <utility>

#include "core/camera/CameraBackend.h"

// Tipos opacos de libgphoto2: solo GphotoBackend.cpp incluye sus headers.
struct _Camera;
struct _GPContext;

namespace tetherstudio {

/// Cámara real por USB mediante libgphoto2 (LGPL, enlace dinámico).
/// Comportamiento medido con la a7C en la F0 (docs/f0/INFORME.md).
class GphotoBackend : public CameraBackend {
public:
    /// Sin argumentos: la primera cámara USB que se detecte. Con `fixed`, siempre
    /// esa (p. ej. Wi-Fi: modelo «PTP/IP Camera», puerto «ptpip:192.168.2.31»).
    explicit GphotoBackend(CameraInfo fixed = {});

    /// Destino fijo para una cámara por Wi-Fi (PTP/IP, CIPA DC-005) en `ip`.
    static CameraInfo wifiTarget(const QString& ip);
    static constexpr auto kPtpIpModel = "PTP/IP Camera";
    ~GphotoBackend() override;
    GphotoBackend(const GphotoBackend&) = delete;
    GphotoBackend& operator=(const GphotoBackend&) = delete;

    QString name() const override {
        return fixed_.port.startsWith(QLatin1String("ptpip:")) ? QStringLiteral("Wi-Fi")
                                                               : QStringLiteral("USB");
    }
    CameraResult<QVector<CameraInfo>> detect() override;
    CameraResult<CameraInfo> open(const CameraInfo& target = {},
                                  OpenMode mode = OpenMode::Fresh) override;
    void close() override;
    bool isOpen() const override { return camera_ != nullptr; }
    CameraResult<QVector<IncomingPhoto>> poll(int timeoutMs) override;
    QVector<IncomingPhoto> takeBuffered() override { return std::exchange(drained_, {}); }
    /// Solo USB: reinicia el puerto de la última cámara que se intentó abrir
    /// (libusb_reset_device), igual que desenchufar el cable.
    bool resetLink() override;
    bool supportsCapture() const override { return true; }
    /// Ajuste «datetime» de libgphoto2 (PTP DateTime), si la cámara lo expone.
    std::optional<QDateTime> clock() override;
    /// «batterylevel» y, en las Sony, «d249» (disparos restantes de la ranura 1).
    CameraPower power() override;
    CameraResult<IncomingPhoto> capture() override;

    /// libgphoto2 nombra las capturas Sony «capt_DSC09110.JPG»; la tarjeta tiene
    /// «DSC09110.ARW». Se quita el prefijo para que la selección case con Lightroom.
    static QString normalizeName(const QString& cameraName);

    /// Versión de libgphoto2 cargada (para el diagnóstico).
    static QString libraryVersion();

    /// En un paquete (.app o AppImage) los controladores de libgphoto2 viajan
    /// dentro: busca `camlibs/` e `iolibs/` junto al ejecutable y exporta
    /// CAMLIBS e IOLIBS antes de la primera llamada a libgphoto2. No toca nada
    /// si ya están definidas o si no hay controladores incluidos. Devuelve la
    /// carpeta usada, o vacío.
    static QString useBundledDrivers(const QString& executableDir);

    /// Igual con las traducciones de libgphoto2 (`<idioma>/LC_MESSAGES/*.mo`):
    /// sin esto las busca en la ruta de quien la compiló (Homebrew, MSYS2), que
    /// en el equipo del cliente no existe. También pide sus mensajes en UTF-8.
    /// Devuelve la carpeta usada, o vacío si el paquete no las lleva.
    static QString useBundledTranslations(const QString& executableDir);

    /// Resumen de los controladores cargados: «N modelos · M puertos». Si es
    /// «0 modelos», libgphoto2 no encontró sus camlibs (paquete roto).
    static QString driverSummary();

    /// Intentos de descarga de un archivo antes de darlo por perdido.
    /// Esperas entre intentos de descarga. En una ráfaga la a7C rechaza la
    /// primera foto mientras sigue disparando (F3, prueba con la cámara): se
    /// reintenta durante ~15 s, no en ráfaga.
    static constexpr std::array<int, 5> kRetryDelaysMs = {500, 1000, 2000, 4000, 8000};
    static constexpr int kMaxDownloadAttempts = int(kRetryDelaysMs.size()) + 1;
    /// Avisos leídos como máximo en un sondeo; el resto queda para el siguiente.
    static constexpr int kMaxEventsPerPoll = 32;
    /// Tope de tiempo para vaciar avisos, aunque la cámara no calle.
    static constexpr int kMaxDrainMs = 3000;

private:
    /// Valor numérico de un ajuste (rango, o texto como «83%»); nada si no está.
    std::optional<double> numberSetting(const char* name);
    /// Archivo anunciado por la cámara que aún no se ha descargado.
    struct PendingFile {
        QString folder;
        QString name;
        int attempts = 0;
        qint64 notBeforeMs = 0;  ///< no reintentar antes de este instante (reloj del backend)
    };

    CameraResult<IncomingPhoto> download(const QString& folder, const QString& name);
    /// Descarga la cola. Lo que falla se reintenta en el siguiente sondeo y,
    /// agotados los intentos, se informa con su nombre en `pendingError_`.
    void fetchPending(QVector<IncomingPhoto>& out);
    /// Descarga en el acto un archivo recién anunciado. libgphoto2 solo guarda
    /// en memoria las últimas capturas de la a7C: si se espera al final de la
    /// ráfaga, las primeras ya no están (F3, prueba con 20 fotos).
    void takeNow(const QString& folder, const QString& name, QVector<IncomingPhoto>& out);
    /// Vacía los avisos en cola. Con `keepFiles`, los archivos nuevos distintos
    /// de `alreadyHave` pasan a la cola de descarga en vez de perderse.
    int drainEvents(int quietMs, bool keepFiles, const QString& alreadyHave = {});

    CameraInfo fixed_;
    QString lastPort_;   ///< el último puerto que se intentó abrir (para resetLink)
    QString lastModel_;  ///< de la última conexión: solo se recupera de la misma cámara
    _GPContext* context_ = nullptr;
    _Camera* camera_ = nullptr;
    QVector<PendingFile> pending_;
    QVector<IncomingPhoto> drained_;  ///< descargadas durante un vaciado; salen en el próximo poll
    QElapsedTimer clock_;
    std::optional<CameraError> pendingError_;
};

}  // namespace tetherstudio
