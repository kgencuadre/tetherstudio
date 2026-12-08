#include "app/StudioProfiles.h"

#include <QFileInfo>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUuid>
#include <algorithm>

namespace tetherstudio {

namespace {
const QString kKeyProfiles = QStringLiteral("studio/profiles");
const QString kKeyActive = QStringLiteral("studio/activeProfile");
constexpr int kMaxName = business::kMaxName;
}  // namespace

bool StudioProfiles::isHex(const QString& text) {
    return std::all_of(text.cbegin(), text.cend(), [](QChar c) {
        return (c >= QLatin1Char('0') && c <= QLatin1Char('9')) ||
               (c >= QLatin1Char('a') && c <= QLatin1Char('f'));
    });
}

const QVector<QPair<QString, QRgb>>& StudioProfiles::palette() {
    static const QVector<QPair<QString, QRgb>> colors = {{QStringLiteral("Oro"), 0xC9A24B},
                                                         {QStringLiteral("Cobre"), 0xC27A4A},
                                                         {QStringLiteral("Oliva"), 0x9AA35E},
                                                         {QStringLiteral("Azul"), 0x6B93C4},
                                                         {QStringLiteral("Marfil"), 0xE6DCC3}};
    return colors;
}

QVariantMap StudioProfile::toMap() const {
    return {{QStringLiteral("id"), id},
            {QStringLiteral("name"), name},
            {QStringLiteral("accentHex"), int(accentHex & 0xFFFFFF)},
            {QStringLiteral("autoConnect"), autoConnect},
            {QStringLiteral("rotateMosaic"), rotateMosaic},
            {QStringLiteral("titleFont"), titleFont},
            {QStringLiteral("overlayFont"), overlayFont},
            {QStringLiteral("titleSize"), titleSize},
            {QStringLiteral("overlaySize"), overlaySize},
            {QStringLiteral("titleAlignment"), titleAlignment},
            {QStringLiteral("overlayAlignment"), overlayAlignment},
            {QStringLiteral("brandImagePath"), brandImagePath},
            {QStringLiteral("appIcon"), appIcon},
            {QStringLiteral("mosaicPlacement"), mosaicPlacement},
            {QStringLiteral("mosaicPercent"), mosaicPercent},
            {QStringLiteral("currency"), business::currencyCode(currency)},
            {QStringLiteral("packages"), business::toJson(packages).toVariantList()},
            {QStringLiteral("advances"),
             [this] {
                 QVariantList out;
                 for (qint64 a : advances) out << double(a);
                 return out;
             }()},
            {QStringLiteral("makeupEnabled"), makeupEnabled},
            {QStringLiteral("makeupPrice"), double(makeupPrice)},
            {QStringLiteral("sessionTypes"), sessionTypes},
            {QStringLiteral("showPrices"), showPrices},
            {QStringLiteral("clientMode"), clientMode},
            {QStringLiteral("pinSalt"), pinSalt},
            {QStringLiteral("pinHash"), pinHash},
            {QStringLiteral("clientCanExport"), clientCanExport}};
}

namespace {

// Lo de negocio: si falta (perfil antiguo), quedan los valores por defecto.
void readBusiness(StudioProfile& p, const QVariantMap& m) {
    using namespace business;
    p.currency = currencyFromCode(m.value(QStringLiteral("currency")).toString());
    if (m.contains(QStringLiteral("packages")))
        p.packages = packagesFromJson(
            QJsonValue::fromVariant(m.value(QStringLiteral("packages"))).toArray());
    if (m.contains(QStringLiteral("advances"))) {
        p.advances.clear();
        for (const QVariant& v : m.value(QStringLiteral("advances")).toList()) {
            const qint64 a = amountFromDouble(v.toDouble());
            if (a > 0 && p.advances.size() < kMaxAdvances) p.advances << clampAmount(a);
        }
    }
    p.makeupEnabled = m.value(QStringLiteral("makeupEnabled"), false).toBool();
    p.makeupPrice = amountFromDouble(m.value(QStringLiteral("makeupPrice")).toDouble());
    if (m.contains(QStringLiteral("sessionTypes"))) {
        p.sessionTypes.clear();
        for (const QString& t : m.value(QStringLiteral("sessionTypes")).toStringList())
            if (const QString c = cleanName(t); !c.isEmpty() && !p.sessionTypes.contains(c) &&
                                                p.sessionTypes.size() < kMaxSessionTypes)
                p.sessionTypes << c;
    }
    p.showPrices = m.value(QStringLiteral("showPrices"), true).toBool();
    // Un PIN dañado no deja el modo a medias: se borra y el modo se apaga.
    p.pinSalt = m.value(QStringLiteral("pinSalt")).toString();
    p.pinHash = m.value(QStringLiteral("pinHash")).toString();
    if (!StudioProfiles::isHex(p.pinSalt) || !StudioProfiles::isHex(p.pinHash) ||
        (!p.pinHash.isEmpty() && p.pinHash.size() != 64)) {
        p.pinSalt.clear();
        p.pinHash.clear();
    }
    p.clientMode = m.value(QStringLiteral("clientMode"), false).toBool() && !p.pinHash.isEmpty();
    p.clientCanExport = m.value(QStringLiteral("clientCanExport"), false).toBool();
}

}  // namespace

StudioProfile StudioProfile::fromMap(const QVariantMap& m) {
    StudioProfile p;
    p.id = m.value(QStringLiteral("id")).toString();
    p.name = business::cleanName(m.value(QStringLiteral("name")).toString());
    if (p.name.isEmpty()) p.name = QStringLiteral("Estudio");  // JSON dañado
    const QRgb accent =
        QRgb(m.value(QStringLiteral("accentHex"), int(p.accentHex)).toInt()) & 0xFFFFFF;
    const auto& pal = StudioProfiles::palette();
    if (std::any_of(pal.cbegin(), pal.cend(),
                    [accent](const auto& c) { return c.second == accent; }))
        p.accentHex = accent;
    p.autoConnect = m.value(QStringLiteral("autoConnect"), true).toBool();
    p.rotateMosaic = m.value(QStringLiteral("rotateMosaic"), true).toBool();
    const auto font = [](const QVariant& v) {
        return v.toString() == QLatin1String("sans") ? QStringLiteral("sans")
                                                     : QStringLiteral("serif");
    };
    const auto align = [](const QVariant& v) {
        return v.toString() == QLatin1String("center") ? QStringLiteral("center")
                                                       : QStringLiteral("left");
    };
    p.titleFont = font(m.value(QStringLiteral("titleFont")));
    p.overlayFont = font(m.value(QStringLiteral("overlayFont")));
    p.titleSize = std::clamp(m.value(QStringLiteral("titleSize"), 72).toInt(),
                             StudioProfiles::kMinTitle, StudioProfiles::kMaxTitle);
    p.overlaySize = std::clamp(m.value(QStringLiteral("overlaySize"), 28).toInt(),
                               StudioProfiles::kMinOverlay, StudioProfiles::kMaxOverlay);
    p.titleAlignment = align(m.value(QStringLiteral("titleAlignment")));
    p.overlayAlignment = align(m.value(QStringLiteral("overlayAlignment")));
    p.brandImagePath = m.value(QStringLiteral("brandImagePath")).toString();
    p.appIcon = std::clamp(m.value(QStringLiteral("appIcon"), 1).toInt(), 1, 10);
    const QString placement = m.value(QStringLiteral("mosaicPlacement")).toString();
    p.mosaicPlacement = placement == QLatin1String("left") || placement == QLatin1String("top")
                            ? placement
                            : QStringLiteral("auto");
    p.mosaicPercent = std::clamp(m.value(QStringLiteral("mosaicPercent"), 35).toInt(), 30, 50);
    readBusiness(p, m);
    return p;
}

StudioProfiles::StudioProfiles(QSettings* settings) : settings_(settings) {}

QVector<StudioProfile> StudioProfiles::all() const {
    QVector<StudioProfile> out;
    const QJsonDocument doc =
        QJsonDocument::fromJson(settings_->value(kKeyProfiles).toString().toUtf8());
    for (const QJsonValue& v : doc.array()) {
        if (!v.isObject() || out.size() >= kMaxProfiles) continue;
        StudioProfile p = StudioProfile::fromMap(v.toObject().toVariantMap());
        if (!p.id.isEmpty()) out << p;
    }
    return out;
}

void StudioProfiles::save(const QVector<StudioProfile>& profiles) const {
    QJsonArray array;
    for (const StudioProfile& p : profiles) array << QJsonObject::fromVariantMap(p.toMap());
    settings_->setValue(kKeyProfiles,
                        QString::fromUtf8(QJsonDocument(array).toJson(QJsonDocument::Compact)));
}

QString StudioProfiles::activeId() const {
    const QString id = settings_->value(kKeyActive).toString();
    const auto list = all();
    return std::any_of(list.cbegin(), list.cend(), [&id](const auto& p) { return p.id == id; })
               ? id
               : QString();
}

std::optional<StudioProfile> StudioProfiles::active() const {
    const QString id = activeId();
    for (const StudioProfile& p : all())
        if (p.id == id) return p;
    return std::nullopt;
}

QString StudioProfiles::create(const QString& name) {
    auto list = all();
    if (list.size() >= StudioProfiles::kMaxProfiles) return {};
    StudioProfile p;
    p.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    p.name = name.trimmed().isEmpty() ? QStringLiteral("Estudio") : name.trimmed().left(kMaxName);
    list << p;
    save(list);
    settings_->setValue(kKeyActive, p.id);
    return p.id;
}

namespace {

/// `wanted` limpio y sin repetir el de otro perfil (el de `selfId` no cuenta): «(2)», «(3)»…
QString uniqueName(const QVector<StudioProfile>& list, const QString& wanted,
                   const QString& selfId) {
    const QString clean = business::cleanName(wanted);
    const QString base = clean.isEmpty() ? QStringLiteral("Estudio") : clean;
    const auto taken = [&list, &selfId](const QString& n) {
        return std::any_of(list.cbegin(), list.cend(),
                           [&](const auto& p) { return p.id != selfId && p.name == n; });
    };
    QString name = base;
    for (int n = 2; taken(name); ++n) name = QStringLiteral("%1 (%2)").arg(base).arg(n);
    return name;
}

}  // namespace

QString StudioProfiles::insert(QVector<StudioProfile> list, StudioProfile profile) {
    if (list.size() >= StudioProfiles::kMaxProfiles) return {};
    profile.clientMode = false;  // hasta crear un PIN en este equipo
    profile.pinSalt.clear();
    profile.pinHash.clear();
    profile.name = uniqueName(list, profile.name, profile.id);
    const QString id = profile.id;
    list << std::move(profile);
    save(list);
    settings_->setValue(kKeyActive, id);
    return id;
}

QString StudioProfiles::add(StudioProfile profile) {
    profile.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    return insert(all(), std::move(profile));
}

QString StudioProfiles::merge(StudioProfile profile) {
    const QUuid uuid = QUuid::fromString(profile.id);
    if (uuid.isNull()) return add(std::move(profile));
    profile.id = uuid.toString(QUuid::WithoutBraces);
    auto list = all();
    const auto it = std::find_if(list.begin(), list.end(),
                                 [&profile](const auto& p) { return p.id == profile.id; });
    if (it == list.end()) return insert(std::move(list), std::move(profile));
    // El PIN y el modo cliente son de este equipo: no viajan en el archivo.
    profile.clientMode = it->clientMode;
    profile.pinSalt = it->pinSalt;
    profile.pinHash = it->pinHash;
    profile.name = uniqueName(list, profile.name, profile.id);
    const QString id = profile.id;
    *it = std::move(profile);
    save(list);
    settings_->setValue(kKeyActive, id);
    return id;
}

bool StudioProfiles::remove(const QString& id) {
    auto list = all();
    const auto it =
        std::remove_if(list.begin(), list.end(), [&id](const auto& p) { return p.id == id; });
    if (it == list.end()) return false;
    list.erase(it, list.end());
    save(list);
    if (settings_->value(kKeyActive).toString() == id) settings_->remove(kKeyActive);
    return true;
}

bool StudioProfiles::setActive(const QString& id) {
    if (id.isEmpty()) {
        settings_->remove(kKeyActive);
        return true;
    }
    const auto list = all();
    if (std::none_of(list.cbegin(), list.cend(), [&id](const auto& p) { return p.id == id; }))
        return false;
    settings_->setValue(kKeyActive, id);
    return true;
}

bool StudioProfiles::update(const QString& key, const QVariant& value) {
    const QString id = activeId();
    if (id.isEmpty()) return false;
    auto list = all();
    for (StudioProfile& p : list) {
        if (p.id != id) continue;
        QVariantMap m = p.toMap();
        if (!m.contains(key) || key == QLatin1String("id")) return false;
        if (key == QLatin1String("brandImagePath")) {
            // Imagen de marca: vacía (quitarla) o un archivo de imagen que se pueda leer.
            const QString path = value.toString();
            if (!path.isEmpty() &&
                (!QFileInfo(path).isFile() || QImageReader(path).format().isEmpty()))
                return false;
        }
        if ((key == QLatin1String("pinSalt") || key == QLatin1String("pinHash")) &&
            !isHex(value.toString()))
            return false;
        if (key == QLatin1String("currency") && business::currencyCode(business::currencyFromCode(
                                                    value.toString())) != value.toString())
            return false;  // moneda desconocida
        if (key == QLatin1String("accentHex")) {
            const QRgb c = QRgb(value.toInt()) & 0xFFFFFF;
            const auto& pal = palette();
            if (std::none_of(pal.cbegin(), pal.cend(),
                             [c](const auto& x) { return x.second == c; }))
                return false;
        }
        m.insert(key, value);
        p = StudioProfile::fromMap(m);  // vuelve a validar y acotar
        // Cada paquete con su id estable, como en la versión de Windows.
        for (business::Package& pack : p.packages)
            if (pack.id.isEmpty()) pack.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        save(list);
        return true;
    }
    return false;
}

}  // namespace tetherstudio
