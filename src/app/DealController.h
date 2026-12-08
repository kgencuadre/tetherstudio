#pragma once

#include <QObject>
#include <QVariantMap>
#include <functional>

#include "app/PhotoModel.h"
#include "app/StudioProfiles.h"
#include "core/business/Pricing.h"

namespace tetherstudio {

/// Paquete de la sesión abierta y su cuenta (paquetes, anticipos y maquillaje
/// del perfil activo). La sesión guarda una copia del paquete: si después
/// cambian los precios del perfil, la sesión conserva los suyos.
class DealController : public QObject {
    Q_OBJECT
    /// Lo que ofrece el perfil: moneda, paquetes, anticipos, maquillaje, tipos.
    Q_PROPERTY(QVariantMap catalog READ catalog NOTIFY catalogChanged)
    /// Cuenta de la sesión: hasDeal, summary, over, totalText, dueText…
    Q_PROPERTY(QVariantMap bill READ bill NOTIFY billChanged)
public:
    DealController(StudioProfiles* profiles, PhotoModel* photos, QObject* parent = nullptr);

    /// Con el candado del modo cliente, `apply` y `clear` no hacen nada.
    void setLockedCheck(std::function<bool()> locked) { locked_ = std::move(locked); }
    /// Sesión abierta, o nullptr. No la posee.
    void setSession(Session* session);
    /// El perfil cambió: hay que leer de nuevo el catálogo.
    void profileChanged();

    QVariantMap catalog() const;
    QVariantMap bill() const;
    /// Paquetes que se ofrecen para un tipo de sesión, como mapas para QML.
    Q_INVOKABLE QVariantList packagesFor(const QString& sessionType) const;
    Q_INVOKABLE QString money(double amount) const;

    /// {type, package (nombre), advance, allPackage, makeup: none|paid|due}.
    /// false si no hay sesión o el paquete no existe en el perfil.
    Q_INVOKABLE bool apply(const QVariantMap& spec);
    Q_INVOKABLE void clear();

    /// Lista para exportar por categorías: {picked, stars: [1–5], grouping:
    /// category|single, separator: lines|comma, naming: bare|arw|jpg|both|number,
    /// includeBill}. Encabezado «Cliente · Tipo · fecha».
    Q_INVOKABLE QString exportList(const QVariantMap& options) const;
    /// La cuenta en líneas de texto, para el pie de la lista; vacía sin paquete.
    QString billText() const;

signals:
    void catalogChanged();
    void billChanged();
    /// El acuerdo de la sesión cambió: hay que guardarla.
    void edited();

private:
    StudioProfile profile() const;  ///< el activo, o los valores por defecto
    bool showPrices() const { return profile().showPrices; }
    QString pickNotice(bool picked, int changed) const;

    StudioProfiles* profiles_;
    PhotoModel* photos_;
    Session* session_ = nullptr;
    std::function<bool()> locked_;
};

}  // namespace tetherstudio
