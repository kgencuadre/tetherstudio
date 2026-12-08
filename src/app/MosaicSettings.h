#pragma once

#include <QObject>
#include <QSettings>
#include <QString>

namespace tetherstudio {

/// Movimiento y aspecto del mosaico de Inicio (`App.mosaicLook`). Vale para este
/// equipo, con o sin perfil. Lo leído de los ajustes se valida: un valor roto vale
/// lo que el de fábrica.
class MosaicSettings : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool motion READ motion WRITE setMotion NOTIFY changed)
    /// «mixed» (variado), «zoom», «pan», «slide» o «flip».
    Q_PROPERTY(QString style READ style WRITE setStyle NOTIFY changed)
    /// Separación entre fotos, en píxeles.
    Q_PROPERTY(int gap READ gap WRITE setGap NOTIFY changed)
    /// Margen entre el mosaico y los bordes de la pantalla, en píxeles.
    Q_PROPERTY(int margin READ margin WRITE setMargin NOTIFY changed)
    /// Redondeo de las esquinas: 0 rectas, 100 completamente redondas.
    Q_PROPERTY(int rounding READ rounding WRITE setRounding NOTIFY changed)
    /// «joined», «classic», «open», «round»; vacío si es una combinación propia.
    Q_PROPERTY(QString preset READ preset NOTIFY changed)

public:
    static constexpr int kMaxGap = 40;
    static constexpr int kMaxMargin = 64;
    static constexpr int kMaxRounding = 100;

    explicit MosaicSettings(QSettings* settings, QObject* parent = nullptr);

    bool motion() const;
    void setMotion(bool on);
    QString style() const;
    void setStyle(const QString& style);
    int gap() const;
    void setGap(int pixels);
    int margin() const;
    void setMargin(int pixels);
    int rounding() const;
    void setRounding(int percent);
    QString preset() const;
    /// Pone separación, margen y esquinas de un estilo hecho; otro id no hace nada.
    Q_INVOKABLE void applyPreset(const QString& id);

signals:
    void changed();

private:
    int number(const QString& key, int fallback, int max) const;
    void setNumber(const QString& key, int value, int current, int max);
    QSettings* settings_;
};

}  // namespace tetherstudio
