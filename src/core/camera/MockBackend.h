#pragma once

#include <QElapsedTimer>
#include <QQueue>
#include <functional>
#include <utility>

#include "core/camera/CameraBackend.h"

namespace tetherstudio {

/// Cámara simulada para la demo y las pruebas. Genera JPEG reales (degradados)
/// y puede seguir un guion de pasos: foto, nada o error.
class MockBackend : public CameraBackend {
public:
    struct Step {
        enum class Type { Photo, Idle, Error, Burst, Repeat, Cut };
        Type type = Type::Idle;
        QString name;
        CameraError::Kind errorKind = CameraError::Kind::Unknown;
        int count = 0;
        int failedReopens = 0;

        static Step photo(QString n) { return {Type::Photo, std::move(n), {}, 0}; }
        static Step idle() { return {}; }
        static Step error(CameraError::Kind k) { return {Type::Error, {}, k, 0}; }
        /// `n` fotos en un solo sondeo, como una ráfaga.
        static Step burst(int n) { return {Type::Burst, {}, {}, n}; }
        /// La última foto otra vez, idéntica (aviso repetido de la cámara).
        static Step repeat() { return {Type::Repeat, {}, {}, 0}; }
        /// Se corta la conexión; mientras tanto se disparan `shots` fotos, que
        /// esperan en la cámara, y fallan los `failedReopens` primeros reintentos.
        static Step cut(int shots, int failedReopens = 0) {
            return {Type::Cut, {}, {}, shots, failedReopens};
        }
    };

    QString name() const override { return QStringLiteral("Prueba"); }
    CameraResult<QVector<CameraInfo>> detect() override;
    CameraResult<CameraInfo> open(const CameraInfo& target = {},
                                  OpenMode mode = OpenMode::Fresh) override;
    void close() override { open_ = false; }
    bool isOpen() const override { return open_; }
    CameraResult<QVector<IncomingPhoto>> poll(int timeoutMs) override;
    QVector<IncomingPhoto> takeBuffered() override { return std::exchange(buffered_, {}); }
    bool supportsCapture() const override { return true; }
    std::optional<QDateTime> clock() override {
        if (!clockOffset_) return std::nullopt;
        return QDateTime::currentDateTime().addSecs(*clockOffset_);
    }
    /// La cámara da su hora, `seconds` por delante (o detrás) del equipo. Sin llamar, no la da.
    void setClockOffset(qint64 seconds) { clockOffset_ = seconds; }
    CameraPower power() override { return power_; }
    void setPower(CameraPower power) { power_ = power; }
    CameraResult<IncomingPhoto> capture() override;

    void script(QVector<Step> steps);
    /// Sin guion: una foto cada `ms` milisegundos (0 = una por poll; -1 = nunca).
    void setAutoInterval(int ms);
    /// `open()` falla con `kind` las próximas `times` veces (-1 = siempre).
    void failOpenWith(CameraError::Kind kind, int times = -1);
    /// resetLink() llama a `handler`; si devuelve true, la cámara vuelve a abrir.
    void onResetLink(std::function<bool()> handler) { resetHandler_ = std::move(handler); }
    /// Con false, el reinicio sale bien pero la cámara sigue sin contestar.
    void setResetHeals(bool heals) { resetHeals_ = heals; }
    bool resetLink() override;

    /// `shots` fotos disparadas sin conexión: esperan en la cámara a que se abra.
    void shootWhileClosed(int shots);

    static QByteArray makeJpeg(int index);

private:
    IncomingPhoto nextPhoto(const QString& name = {});
    IncomingPhoto last_;
    QVector<IncomingPhoto> waiting_;   ///< disparadas sin conexión, aún en la «cámara»
    QVector<IncomingPhoto> buffered_;  ///< recuperadas al abrir, aún sin entregar

    QQueue<Step> steps_;
    bool open_ = false;
    int counter_ = 0;
    int autoIntervalMs_ = -1;
    QElapsedTimer sinceLast_;
    CameraError::Kind openError_ = CameraError::Kind::Unknown;
    int openFailures_ = 0;
    std::function<bool()> resetHandler_;
    bool resetHeals_ = true;
    std::optional<qint64> clockOffset_;
    CameraPower power_;
};

}  // namespace tetherstudio
