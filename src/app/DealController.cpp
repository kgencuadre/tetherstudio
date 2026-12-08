#include "app/DealController.h"

#include "core/export/CategoryExport.h"

namespace tetherstudio {

using namespace business;

DealController::DealController(StudioProfiles* profiles, PhotoModel* photos, QObject* parent)
    : QObject(parent), profiles_(profiles), photos_(photos) {
    connect(photos_, &PhotoModel::countsChanged, this, &DealController::billChanged);
    photos_->setPickNotice(
        [this](bool picked, int changed) { return pickNotice(picked, changed); });
}

void DealController::setSession(Session* session) {
    session_ = session;
    emit billChanged();
}

void DealController::profileChanged() {
    emit catalogChanged();
    emit billChanged();
}

StudioProfile DealController::profile() const {
    const auto active = profiles_->active();
    return active ? *active : StudioProfile{};
}

QString DealController::money(double amount) const {
    return formatMoney(amountFromDouble(amount), profile().currency);
}

namespace {

QVariantMap packageMap(const Package& p, Currency currency) {
    QVariantMap m = toJson(p).toVariantMap();
    m.insert(QStringLiteral("priceText"), formatMoney(p.price, currency));
    m.insert(QStringLiteral("extraText"), formatMoney(p.extraPrice, currency));
    m.insert(QStringLiteral("extraPrice"), double(p.extraPrice));
    return m;
}

}  // namespace

QVariantMap DealController::catalog() const {
    const StudioProfile p = profile();
    QVariantList packages;
    for (const Package& pack : p.packages) packages << packageMap(pack, p.currency);
    QVariantList advances;
    for (qint64 a : p.advances)
        advances << QVariantMap{{QStringLiteral("amount"), double(a)},
                                {QStringLiteral("text"), formatMoney(a, p.currency)}};
    return {{QStringLiteral("currency"), currencyCode(p.currency)},
            {QStringLiteral("packages"), packages},
            {QStringLiteral("advances"), advances},
            {QStringLiteral("makeupEnabled"), p.makeupEnabled},
            {QStringLiteral("makeupPrice"), double(p.makeupPrice)},
            {QStringLiteral("makeupText"), formatMoney(p.makeupPrice, p.currency)},
            {QStringLiteral("sessionTypes"), p.sessionTypes},
            {QStringLiteral("showPrices"), p.showPrices}};
}

QVariantList DealController::packagesFor(const QString& sessionType) const {
    const StudioProfile p = profile();
    QVariantList out;
    for (const Package& pack : business::packagesFor(p.packages, sessionType))
        out << packageMap(pack, p.currency);
    return out;
}

bool DealController::apply(const QVariantMap& spec) {
    if (!session_ || (locked_ && locked_())) return false;
    const StudioProfile p = profile();
    const QString wanted = spec.value(QStringLiteral("package")).toString();
    const auto it = std::find_if(p.packages.cbegin(), p.packages.cend(),
                                 [&wanted](const Package& x) { return x.name == wanted; });
    if (it == p.packages.cend()) return false;
    Deal d;
    d.currency = p.currency;
    d.package = *it;  // copia: la sesión conserva estos precios
    d.sessionType = cleanName(spec.value(QStringLiteral("type")).toString());
    d.advance = spec.value(QStringLiteral("allPackage")).toBool()
                    ? it->price
                    : amountFromDouble(spec.value(QStringLiteral("advance")).toDouble());
    const QString makeup = spec.value(QStringLiteral("makeup")).toString();
    d.makeup = makeup == QLatin1String("paid")  ? Makeup::Paid
               : makeup == QLatin1String("due") ? Makeup::Due
                                                : Makeup::None;
    d.makeupPrice = d.makeup == Makeup::None ? 0 : p.makeupPrice;
    session_->deal = d;
    emit billChanged();
    emit edited();
    return true;
}

void DealController::clear() {
    if (!session_ || !session_->deal || (locked_ && locked_())) return;
    session_->deal.reset();
    emit billChanged();
    emit edited();
}

QString DealController::billText() const {
    if (!session_ || !session_->deal) return {};
    const Deal& d = *session_->deal;
    const Currency cur = d.currency;
    const Bill b = computeBill(d, session_->pickedCount());
    QStringList lines;
    lines << tr("Paquete %1 · %2 incluidas · %3")
                 .arg(d.package.name)
                 .arg(b.included)
                 .arg(formatMoney(d.package.price, cur));
    if (b.extra > 0)
        lines << tr("%1 extra × %2 = %3")
                     .arg(b.extra)
                     .arg(formatMoney(b.unitPrice, cur), formatMoney(b.extraTotal, cur));
    if (d.makeup != Makeup::None)
        lines << tr("Maquillaje (%1) %2")
                     .arg(d.makeup == Makeup::Paid ? tr("pagado") : tr("por pagar"),
                          formatMoney(b.makeup, cur));
    lines << tr("Total %1 · Pagado %2 · Falta %3")
                 .arg(formatMoney(b.total, cur), formatMoney(b.paid, cur), formatMoney(b.due, cur));
    return lines.join(QLatin1Char('\n'));
}

QString DealController::exportList(const QVariantMap& m) const {
    if (!session_) return {};
    using namespace CategoryExport;
    Options o;
    o.picked = m.value(QStringLiteral("picked"), true).toBool();
    for (const QVariant& v : m.value(QStringLiteral("stars")).toList())
        if (const int n = v.toInt(); n >= 1 && n <= Session::kMaxRating) o.stars.insert(n);
    o.grouping = m.value(QStringLiteral("grouping")).toString() == QLatin1String("single")
                     ? Grouping::SingleList
                     : Grouping::ByCategory;
    o.separator = m.value(QStringLiteral("separator")).toString() == QLatin1String("comma")
                      ? Separator::Comma
                      : Separator::Lines;
    const QString naming = m.value(QStringLiteral("naming")).toString();
    o.naming = naming == QLatin1String("bare")     ? Naming::Bare
               : naming == QLatin1String("jpg")    ? Naming::Jpg
               : naming == QLatin1String("both")   ? Naming::Both
               : naming == QLatin1String("number") ? Naming::NumberOnly
                                                   : Naming::Arw;
    QStringList head{session_->name};
    if (session_->deal && !session_->deal->sessionType.isEmpty())
        head << session_->deal->sessionType;
    if (session_->createdAt.isValid())
        head << session_->createdAt.toLocalTime().toString(QStringLiteral("dd-MM-yyyy"));
    o.header = head.join(QStringLiteral(" · "));
    if (m.value(QStringLiteral("includeBill")).toBool()) o.footer = billText();
    return build(*session_, o);
}

QVariantMap DealController::bill() const {
    if (!session_ || !session_->deal) return {{QStringLiteral("hasDeal"), false}};
    const Deal& d = *session_->deal;
    const Currency cur = d.currency;
    const Bill b = computeBill(d, session_->pickedCount());
    const bool prices = showPrices();
    QString summary = tr("%1 %2 / %3 · %4 extra")
                          .arg(d.package.name.toUpper())
                          .arg(b.picked)
                          .arg(b.included)
                          .arg(b.extra);
    // Cuánto cuestan las que sobran, según el precio por foto y las rebajas.
    if (prices && b.extra > 0) summary += tr(" (%1)").arg(formatMoney(b.extraTotal, cur));
    if (prices)
        summary +=
            tr(" · Total %1 · Falta %2").arg(formatMoney(b.total, cur), formatMoney(b.due, cur));
    const auto text = [cur](qint64 v) { return formatMoney(v, cur); };
    return {{QStringLiteral("hasDeal"), true},
            {QStringLiteral("packageName"), d.package.name},
            {QStringLiteral("sessionType"), d.sessionType},
            {QStringLiteral("summary"), summary},
            {QStringLiteral("over"), b.picked > b.included},
            {QStringLiteral("showPrices"), prices},
            {QStringLiteral("picked"), b.picked},
            {QStringLiteral("included"), b.included},
            {QStringLiteral("extra"), b.extra},
            {QStringLiteral("priceText"), text(d.package.price)},
            {QStringLiteral("unitText"), text(b.unitPrice)},
            {QStringLiteral("extraText"), text(b.extraTotal)},
            {QStringLiteral("makeup"), d.makeup == Makeup::Paid  ? QStringLiteral("paid")
                                       : d.makeup == Makeup::Due ? QStringLiteral("due")
                                                                 : QStringLiteral("none")},
            {QStringLiteral("makeupText"), text(b.makeup)},
            {QStringLiteral("advance"), double(d.advance)},
            {QStringLiteral("advanceText"), text(d.advance)},
            {QStringLiteral("totalText"), text(b.total)},
            {QStringLiteral("paidText"), text(b.paid)},
            {QStringLiteral("dueText"), text(b.due)}};
}

// Con paquete: «18 de 20 elegidas · quedan 2», «Paquete completo · 20 de 20»,
// «Foto extra · 21 de 20 · Excedente $3.000 · Total $143.000» (el total solo si no
// es lo mismo que el excedente: paquete sin precio). Sin paquete, el aviso de siempre.
QString DealController::pickNotice(bool picked, int /*changed*/) const {
    if (!session_ || !session_->deal) return {};
    const Bill b = computeBill(*session_->deal, session_->pickedCount());
    if (!picked) return tr("Elegida quitada · %1 de %2 elegidas").arg(b.picked).arg(b.included);
    if (b.picked < b.included)
        return tr("%1 de %2 elegidas · quedan %3")
            .arg(b.picked)
            .arg(b.included)
            .arg(b.included - b.picked);
    if (b.picked == b.included)
        return tr("Paquete completo · %1 de %2").arg(b.picked).arg(b.included);
    QString text = tr("Foto extra · %1 de %2").arg(b.picked).arg(b.included);
    if (!showPrices()) return text;
    const Currency cur = session_->deal->currency;
    text += tr(" · Excedente %1").arg(formatMoney(b.extraTotal, cur));
    if (b.total != b.extraTotal) text += tr(" · Total %1").arg(formatMoney(b.total, cur));
    return text;
}

}  // namespace tetherstudio
