#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QVector>

class QQuickWindow;

namespace tetherstudio {

/// Puerta F2: sesión con N fotos generadas, desplazamiento continuo de la
/// galería y medida de los tiempos entre fotogramas y de la memoria.
class Bench : public QObject {
    Q_OBJECT
public:
    Bench(int photos, QString root);

    /// Crea la sesión con las fotos. false si algo falla (ya informado).
    bool prepare();
    void attach(QQuickWindow* window);

    QString root() const { return root_; }
    QString sessionFolder() const { return sessionFolder_; }

    static constexpr int kWarmupMs = 3000;
    static constexpr int kMeasureMs = 12000;
    static constexpr double kMaxP95Ms = 20.0;       ///< 60 Hz = 16,7 ms por fotograma
    static constexpr double kMaxMegabytes = 600.0;  ///< 400 MB hasta el 5-dic; la app creció (P051)

private:
    void report();

    int photos_;
    QString root_;
    QString sessionFolder_;
    QElapsedTimer clock_;
    qint64 last_ = -1;
    QVector<qint64> frameNs_;
};

}  // namespace tetherstudio
