#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>
#include <optional>

namespace tetherstudio::business {

/// Importes enteros, en la unidad de la moneda (pesos, dólares…), con tope para
/// que ninguna cuenta desborde.
inline constexpr qint64 kMaxAmount = 1'000'000'000'000;  // un billón
inline constexpr int kMaxName = 80;
inline constexpr int kMaxPackages = 50;
inline constexpr int kMaxTiers = 20;
inline constexpr int kMaxAdvances = 20;
inline constexpr int kMaxSessionTypes = 50;
inline constexpr int kMaxPhotos = 100'000;

enum class Currency { CLP, USD, EUR, MXN };

/// «$3.000» en pesos chilenos (punto de miles, sin decimales); «US$3,000»,
/// «3.000 €», «MX$3,000» en las otras.
QString formatMoney(qint64 amount, Currency currency);
QString currencyCode(Currency currency);
Currency currencyFromCode(const QString& code);  ///< desconocida → CLP

/// Rebaja por cantidad: «desde N fotos extra», precio fijo por foto o un % de
/// descuento sobre el precio base por foto extra.
struct Tier {
    int fromExtra = 0;
    std::optional<qint64> unitPrice;  ///< si no hay, se usa percentOff
    int percentOff = 0;               ///< 0–100
};

struct Package {
    QString id;  ///< estable; lo usa la versión de Windows para reconocer el paquete
    QString name;
    int included = 0;       ///< fotos incluidas
    qint64 price = 0;       ///< precio del paquete
    qint64 extraPrice = 0;  ///< precio base por foto extra
    QVector<Tier> tiers;
    QStringList sessionTypes;  ///< dónde se ofrece; vacío = en todos
};

enum class Makeup { None, Paid, Due };

/// Lo acordado en una sesión: una copia del paquete (con sus tramos), el
/// anticipo, el tipo y el maquillaje. Si cambian los precios del perfil, la
/// sesión conserva los suyos.
struct Deal {
    Currency currency = Currency::CLP;  ///< la del perfil al crear la sesión
    Package package;
    qint64 advance = 0;
    QString sessionType;
    Makeup makeup = Makeup::None;
    qint64 makeupPrice = 0;
};

struct Bill {
    int picked = 0;
    int included = 0;
    int extra = 0;
    qint64 unitPrice = 0;  ///< precio de cada extra según el tramo alcanzado
    qint64 extraTotal = 0;
    qint64 makeup = 0;
    qint64 total = 0;
    qint64 paid = 0;
    qint64 due = 0;
};

/// Precio de cada foto extra con `extra` extras: el tramo de mínimo más alto
/// alcanzado, aplicado a todas (precio por volumen).
qint64 unitPriceFor(const Package& package, int extra);
/// Solo cuentan las elegidas. extra = max(0, elegidas − incluidas);
/// total = precio + extra × precio por foto + maquillaje;
/// pagado = anticipo + maquillaje si está pagado; falta = max(0, total − pagado).
Bill computeBill(const Deal& deal, int picked);

/// Paquetes que se ofrecen para un tipo de sesión.
QVector<Package> packagesFor(const QVector<Package>& all, const QString& sessionType);

/// Nombre sin caracteres de control y de 80 como máximo.
QString cleanName(const QString& name);
qint64 clampAmount(qint64 amount);
/// De un número de JSON o QML: NaN, infinito o negativo → 0; enorme → el tope.
qint64 amountFromDouble(double value);
Package sanitized(Package package);

/// JSON con los nombres de la versión de Windows: «extraBase», tramos
/// { "from", "percent", "value" } y, en el acuerdo, «paid» para el anticipo.
/// Lee también los nombres antiguos de la Mac.
QJsonObject toJson(const Package& package);
Package packageFromJson(const QJsonObject& json);  ///< siempre válido: corrige o descarta
QJsonObject toJson(const Deal& deal);
Deal dealFromJson(const QJsonObject& json);
QJsonArray toJson(const QVector<Package>& packages);
QVector<Package> packagesFromJson(const QJsonArray& json);

}  // namespace tetherstudio::business
