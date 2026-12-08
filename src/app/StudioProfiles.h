#pragma once

#include <QColor>
#include <QSettings>
#include <QString>
#include <QVariantMap>
#include <QVector>
#include <optional>

#include "core/business/Pricing.h"

namespace tetherstudio {

/// Perfil de estudio (CAP-80). Los nombres de campo son los del Anexo 2 de la
/// especificación, para poder importar después los perfiles de la app anterior.
struct StudioProfile {
    QString id;
    QString name;
    QRgb accentHex = 0xC9A24B;
    bool autoConnect = true;
    bool rotateMosaic = true;
    QString titleFont = QStringLiteral("serif");  ///< «serif» o «sans»
    QString overlayFont = QStringLiteral("serif");
    int titleSize = 72;
    int overlaySize = 28;
    QString titleAlignment = QStringLiteral("left");  ///< «left» o «center»
    QString overlayAlignment = QStringLiteral("left");
    QString brandImagePath;
    int appIcon = 1;  ///< 1–10
    /// Mosaico de Inicio: «auto» (a la izquierda en horizontal, arriba en vertical
    /// o estrecho), «left» o «top»; ancho o alto entre el 30 y el 50 %.
    QString mosaicPlacement = QStringLiteral("auto");
    int mosaicPercent = 35;

    // Negocio: moneda, paquetes, anticipos ofrecidos, maquillaje y tipos de sesión.
    business::Currency currency = business::Currency::CLP;
    QVector<business::Package> packages;
    QVector<qint64> advances{10'000, 20'000, 30'000, 40'000, 50'000};
    bool makeupEnabled = false;
    qint64 makeupPrice = 0;
    QStringList sessionTypes{QStringLiteral("Cumpleaños"), QStringLiteral("Navidad"),
                             QStringLiteral("Book"), QStringLiteral("Familia"),
                             QStringLiteral("Embarazo")};
    /// Apagado: en pantalla completa, avisos y modo cliente solo se ven cantidades.
    bool showPrices = true;

    // Modo cliente: el PIN se guarda con sal y SHA-256, nunca en claro, y nunca
    // sale del equipo (no se exporta con el perfil).
    bool clientMode = false;
    QString pinSalt;
    QString pinHash;
    bool clientCanExport = false;

    QVariantMap toMap() const;
    static StudioProfile fromMap(const QVariantMap& map);
};

/// Lista de perfiles guardada en los ajustes (`studio/profiles` como JSON y
/// `studio/activeProfile`). Valida cada valor: lo que viene del archivo de
/// ajustes no se da por bueno.
class StudioProfiles {
public:
    explicit StudioProfiles(QSettings* settings);

    /// Colores de acento permitidos: oro, cobre, oliva, azul, marfil.
    static const QVector<QPair<QString, QRgb>>& palette();
    /// Solo cifras y a–f (el PIN guardado); vacío también vale.
    static bool isHex(const QString& text);

    QVector<StudioProfile> all() const;
    std::optional<StudioProfile> active() const;
    QString activeId() const;

    /// Crea un perfil (con los valores por defecto) y lo deja activo. Devuelve su id.
    QString create(const QString& name);
    /// Añade una copia de `profile` como perfil nuevo (id nuevo; nombre repetido →
    /// «(2)»), sin modo cliente, y la deja activa. Vacío si ya hay 50.
    QString add(StudioProfile profile);
    /// Perfil que viene de otro equipo. Si su id (un UUID) ya está aquí, se
    /// actualiza ese perfil conservando el PIN y el modo cliente de este equipo; si
    /// no, se añade con ese mismo id, para que las sesiones de los dos puestos casen.
    /// Sin un UUID válido, es como add(). Lo deja activo. Vacío si ya hay 50.
    QString merge(StudioProfile profile);
    bool remove(const QString& id);
    /// Vacío = «Sin perfil».
    bool setActive(const QString& id);
    /// Cambia un campo del perfil activo. false si no hay perfil o el valor no vale.
    bool update(const QString& key, const QVariant& value);

    static constexpr int kMaxProfiles = 50;
    static constexpr int kMinTitle = 32, kMaxTitle = 120;
    static constexpr int kMinOverlay = 16, kMaxOverlay = 56;

private:
    void save(const QVector<StudioProfile>& profiles) const;
    /// Añade `profile` con su id tal cual, sin modo cliente y con nombre único.
    QString insert(QVector<StudioProfile> list, StudioProfile profile);
    QSettings* settings_;
};

}  // namespace tetherstudio
