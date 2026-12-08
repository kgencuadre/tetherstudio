#include "core/business/Pricing.h"

#include <algorithm>
#include <cmath>

namespace tetherstudio::business {

namespace {

QString groupDigits(qint64 value, QChar separator) {
    QString digits = QString::number(value);
    for (qsizetype i = digits.size() - 3; i > 0; i -= 3) digits.insert(i, separator);
    return digits;
}

qint64 amountFrom(const QJsonValue& v) { return amountFromDouble(v.toDouble()); }

}  // namespace

qint64 amountFromDouble(double value) {
    if (!std::isfinite(value) || value <= 0) return 0;
    if (value >= double(kMaxAmount)) return kMaxAmount;  // antes del cast: nada de desbordes
    return qint64(value);
}

qint64 clampAmount(qint64 amount) { return std::clamp<qint64>(amount, 0, kMaxAmount); }

QString formatMoney(qint64 amount, Currency currency) {
    const QString sign = amount < 0 ? QStringLiteral("-") : QString();
    const qint64 abs = amount < 0 ? -amount : amount;
    switch (currency) {
        case Currency::CLP: return sign + QStringLiteral("$") + groupDigits(abs, QLatin1Char('.'));
        case Currency::USD:
            return sign + QStringLiteral("US$") + groupDigits(abs, QLatin1Char(','));
        case Currency::EUR: return sign + groupDigits(abs, QLatin1Char('.')) + QStringLiteral(" €");
        case Currency::MXN:
            return sign + QStringLiteral("MX$") + groupDigits(abs, QLatin1Char(','));
    }
    return QString::number(amount);
}

QString currencyCode(Currency currency) {
    switch (currency) {
        case Currency::CLP: return QStringLiteral("CLP");
        case Currency::USD: return QStringLiteral("USD");
        case Currency::EUR: return QStringLiteral("EUR");
        case Currency::MXN: return QStringLiteral("MXN");
    }
    return QStringLiteral("CLP");
}

Currency currencyFromCode(const QString& code) {
    for (Currency c : {Currency::USD, Currency::EUR, Currency::MXN})
        if (code == currencyCode(c)) return c;
    return Currency::CLP;
}

qint64 unitPriceFor(const Package& package, int extra) {
    const Tier* best = nullptr;
    for (const Tier& t : package.tiers)
        if (extra >= t.fromExtra && (!best || t.fromExtra > best->fromExtra)) best = &t;
    if (!best) return package.extraPrice;
    if (best->unitPrice) return clampAmount(*best->unitPrice);
    const int pct = std::clamp(best->percentOff, 0, 100);
    return package.extraPrice * (100 - pct) / 100;
}

Bill computeBill(const Deal& deal, int picked) {
    Bill b;
    b.picked = std::clamp(picked, 0, kMaxPhotos);
    b.included = std::max(0, deal.package.included);
    b.extra = std::max(0, b.picked - b.included);
    b.unitPrice = unitPriceFor(deal.package, b.extra);
    // Con importes y fotos acotados, el producto cabe en 64 bits; el total se acota.
    b.extraTotal = clampAmount(b.extra * b.unitPrice);
    b.makeup = deal.makeup == Makeup::None ? 0 : clampAmount(deal.makeupPrice);
    b.total = clampAmount(clampAmount(deal.package.price) + b.extraTotal + b.makeup);
    b.paid = clampAmount(clampAmount(deal.advance) + (deal.makeup == Makeup::Paid ? b.makeup : 0));
    b.due = std::max<qint64>(0, b.total - b.paid);
    return b;
}

QVector<Package> packagesFor(const QVector<Package>& all, const QString& sessionType) {
    QVector<Package> out;
    std::copy_if(all.cbegin(), all.cend(), std::back_inserter(out), [&](const Package& p) {
        return p.sessionTypes.isEmpty() || p.sessionTypes.contains(sessionType);
    });
    return out;
}

QString cleanName(const QString& name) {
    QString out;
    for (const QChar c : name)
        if (!c.isNull() && c.category() != QChar::Other_Control) out += c;
    return out.trimmed().left(kMaxName);
}

Package sanitized(Package p) {
    p.name = cleanName(p.name);
    p.included = std::clamp(p.included, 0, kMaxPhotos);
    p.price = clampAmount(p.price);
    p.extraPrice = clampAmount(p.extraPrice);
    if (p.tiers.size() > kMaxTiers) p.tiers.resize(kMaxTiers);
    for (Tier& t : p.tiers) {
        t.fromExtra = std::clamp(t.fromExtra, 0, kMaxPhotos);
        if (t.unitPrice) t.unitPrice = clampAmount(*t.unitPrice);
        t.percentOff = std::clamp(t.percentOff, 0, 100);
    }
    QStringList types;
    for (const QString& t : std::as_const(p.sessionTypes))
        if (const QString c = cleanName(t); !c.isEmpty() && types.size() < kMaxSessionTypes)
            types << c;
    p.sessionTypes = types;
    return p;
}

QJsonObject toJson(const Package& p) {
    QJsonArray tiers;
    for (const Tier& t : p.tiers) {
        const bool percent = !t.unitPrice.has_value();
        tiers.append(QJsonObject{
            {QStringLiteral("from"), t.fromExtra},
            {QStringLiteral("percent"), percent},
            {QStringLiteral("value"), percent ? double(t.percentOff) : double(*t.unitPrice)}});
    }
    QJsonObject o{{QStringLiteral("name"), p.name},
                  {QStringLiteral("included"), p.included},
                  {QStringLiteral("price"), double(p.price)},
                  {QStringLiteral("extraBase"), double(p.extraPrice)},
                  {QStringLiteral("tiers"), tiers},
                  {QStringLiteral("sessionTypes"), QJsonArray::fromStringList(p.sessionTypes)}};
    if (!p.id.isEmpty()) o.insert(QStringLiteral("id"), p.id);
    return o;
}

Package packageFromJson(const QJsonObject& j) {
    Package p;
    p.id = cleanName(j.value(QStringLiteral("id")).toString());
    p.name = j.value(QStringLiteral("name")).toString();
    p.included = j.value(QStringLiteral("included")).toInt();
    p.price = amountFrom(j.value(QStringLiteral("price")));
    p.extraPrice =
        amountFrom(j.contains(QStringLiteral("extraBase")) ? j.value(QStringLiteral("extraBase"))
                                                           : j.value(QStringLiteral("extraPrice")));
    for (const QJsonValue& v : j.value(QStringLiteral("tiers")).toArray()) {
        if (p.tiers.size() >= kMaxTiers) break;
        const QJsonObject o = v.toObject();
        Tier t;
        if (o.contains(QStringLiteral("from"))) {  // nombres de Windows
            t.fromExtra = o.value(QStringLiteral("from")).toInt();
            if (o.value(QStringLiteral("percent")).toBool())
                t.percentOff = o.value(QStringLiteral("value")).toInt();
            else
                t.unitPrice = amountFrom(o.value(QStringLiteral("value")));
        } else {  // nombres antiguos de la Mac
            t.fromExtra = o.value(QStringLiteral("fromExtra")).toInt();
            if (o.contains(QStringLiteral("unitPrice")))
                t.unitPrice = amountFrom(o.value(QStringLiteral("unitPrice")));
            else
                t.percentOff = o.value(QStringLiteral("percentOff")).toInt();
        }
        p.tiers << t;
    }
    for (const QJsonValue& v : j.value(QStringLiteral("sessionTypes")).toArray())
        p.sessionTypes << v.toString();
    return sanitized(p);
}

namespace {
QString makeupCode(Makeup m) {
    return m == Makeup::Paid  ? QStringLiteral("paid")
           : m == Makeup::Due ? QStringLiteral("due")
                              : QStringLiteral("none");
}
Makeup makeupFrom(const QString& code) {
    return code == QStringLiteral("paid")  ? Makeup::Paid
           : code == QStringLiteral("due") ? Makeup::Due
                                           : Makeup::None;
}
}  // namespace

QJsonObject toJson(const Deal& d) {
    return {{QStringLiteral("currency"), currencyCode(d.currency)},
            {QStringLiteral("package"), toJson(d.package)},
            {QStringLiteral("paid"), double(d.advance)},
            {QStringLiteral("sessionType"), d.sessionType},
            {QStringLiteral("makeup"), makeupCode(d.makeup)},
            {QStringLiteral("makeupPrice"), double(d.makeupPrice)}};
}

Deal dealFromJson(const QJsonObject& j) {
    Deal d;
    d.package = packageFromJson(j.value(QStringLiteral("package")).toObject());
    d.currency = currencyFromCode(j.value(QStringLiteral("currency")).toString());
    d.advance = amountFrom(j.contains(QStringLiteral("paid")) ? j.value(QStringLiteral("paid"))
                                                              : j.value(QStringLiteral("advance")));
    d.sessionType = cleanName(j.value(QStringLiteral("sessionType")).toString());
    d.makeup = makeupFrom(j.value(QStringLiteral("makeup")).toString());
    d.makeupPrice = amountFrom(j.value(QStringLiteral("makeupPrice")));
    return d;
}

QJsonArray toJson(const QVector<Package>& packages) {
    QJsonArray out;
    for (const Package& p : packages) out.append(toJson(p));
    return out;
}

QVector<Package> packagesFromJson(const QJsonArray& json) {
    QVector<Package> out;
    for (const QJsonValue& v : json) {
        if (out.size() >= kMaxPackages) break;
        out << packageFromJson(v.toObject());
    }
    return out;
}

}  // namespace tetherstudio::business
