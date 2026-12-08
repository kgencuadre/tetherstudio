#include "core/session/SessionManifest.h"

#include <QJsonArray>
#include <QJsonParseError>
#include <functional>

#include "core/session/SessionName.h"

namespace tetherstudio::SessionManifest {

namespace {

// «DSC09872»: un nombre de archivo sin extensión; lo de fuera se acota.
constexpr int kMaxMissingName = 64;

// Sin milisegundos, como la versión de Windows: el id calculado depende del texto.
QString isoUtc(const QDateTime& t) {
    return t.isValid() ? t.toUTC().toString(Qt::ISODate) : QString();
}
QString isoUtcMs(const QDateTime& t) {
    return t.isValid() ? t.toUTC().toString(Qt::ISODateWithMs) : QString();
}

QDateTime parseTime(const QJsonValue& v) {
    const QString text = v.toString();
    QDateTime t = QDateTime::fromString(text, Qt::ISODateWithMs);
    if (!t.isValid()) t = QDateTime::fromString(text, Qt::ISODate);
    return t;
}

bool safeFile(const QString& file) {
    // En las sesiones antiguas las fotos están junto al manifiesto: nunca es una foto.
    return SessionName::isSafeFileName(file) && !file.contains(QLatin1String("..")) &&
           file.compare(QLatin1String(kFileName), Qt::CaseInsensitive) != 0;
}

// Formato v1 de la Mac: «photos» con un objeto por foto.
void readMacPhotos(Session& s, const QJsonArray& photos, const std::function<void()>& skip) {
    for (const QJsonValue& value : photos) {
        const QJsonObject o = value.toObject();
        const QString file = o.value("file").toString();
        if (!value.isObject() || !safeFile(file) ||
            !s.addPhoto(file, parseTime(o.value("arrivedAt")))) {
            skip();
            continue;
        }
        s.setRating(file, o.value("rating").toInt(0));
        s.setPicked(file, o.value("picked").toBool(false));
        s.setRenderable(file, o.value("renderable").toBool(true));
    }
}

// Esquema v2 (Windows y Mac): nombres en «photos», marcas en «selected» y «ratings».
void readSharedPhotos(Session& s, const QJsonObject& root, const std::function<void()>& skip) {
    const QJsonObject info = root.value("photoInfo").toObject();
    for (const QJsonValue& value : root.value("photos").toArray()) {
        const QString file = value.toString();
        const QJsonObject extra = info.value(file).toObject();
        QDateTime arrived = parseTime(extra.value("arrivedAt"));
        if (!arrived.isValid()) arrived = s.createdAt;  // Windows no la guarda
        if (!safeFile(file) || !s.addPhoto(file, arrived)) {
            skip();
            continue;
        }
        s.setRenderable(file, extra.value("renderable").toBool(true));
        s.setCamera(file, extra.value("camera").toString());
    }
    for (const QJsonValue& v : root.value("selected").toArray()) s.setPicked(v.toString(), true);
    const QJsonObject ratings = root.value("ratings").toObject();
    for (auto it = ratings.begin(); it != ratings.end(); ++it)
        s.setRating(it.key(), it.value().toInt(0));
}

}  // namespace

QByteArray toJson(const Session& session, const QJsonObject& base) {
    QJsonArray photos;
    QJsonArray selected;
    QJsonObject ratings;
    QJsonObject info;
    for (const Photo& p : session.photos()) {
        photos.append(p.file);
        if (p.picked) selected.append(p.file);
        if (p.rating > 0) ratings.insert(p.file, p.rating);
        QJsonObject extra{{"arrivedAt", isoUtcMs(p.arrivedAt)}};
        if (!p.renderable) extra.insert("renderable", false);
        if (!p.camera.isEmpty()) extra.insert("camera", p.camera);
        info.insert(p.file, extra);
    }
    QJsonObject root = base;
    // Lo del formato v1 de la Mac ya no se escribe.
    root.remove("format");
    root.remove("version");
    root.insert("schemaVersion", kSchemaVersion);
    if (!session.id.isEmpty()) root.insert("id", session.id);
    root.insert("name", session.name);
    root.insert("createdAt", isoUtc(session.createdAt));
    root.insert("photos", photos);
    root.insert("selected", selected);
    root.insert("ratings", ratings);
    root.insert("photoInfo", info);
    QJsonArray missing;
    for (const MissingPhotos& m : session.missing)
        missing.append(QJsonObject{
            {"camera", m.camera}, {"first", m.first}, {"last", m.last}, {"count", m.count}});
    if (missing.isEmpty())
        root.remove("missingOnCard");
    else
        root.insert("missingOnCard", missing);
    if (session.deal)
        root.insert("deal", business::toJson(*session.deal));
    else
        root.remove("deal");
    // El origen no se borra si no se conoce: otra app pudo escribirlo.
    if (!session.origin.profileId.isEmpty()) root.insert("profileId", session.origin.profileId);
    if (!session.origin.stationId.isEmpty())
        root.insert("createdOn", QJsonObject{{"stationId", session.origin.stationId},
                                             {"name", session.origin.stationName}});
    return QJsonDocument(root).toJson(QJsonDocument::Indented);
}

Result<Session> fromJson(const QByteArray& json, int* skipped) {
    if (skipped) *skipped = 0;
    const auto skip = [skipped] {
        if (skipped) ++*skipped;
    };
    QJsonParseError error{};
    const QJsonDocument doc = QJsonDocument::fromJson(json, &error);
    if (error.error != QJsonParseError::NoError)
        return fail(QStringLiteral("JSON inválido: %1").arg(error.errorString()));
    if (!doc.isObject()) return fail(QStringLiteral("El manifiesto no es un objeto JSON"));
    const QJsonObject root = doc.object();

    const bool macV1 = root.contains("format");
    if (macV1) {
        const QString format = root.value("format").toString();
        if (format != QLatin1String(kLegacyFormat) && format != QLatin1String(kOldNameFormat))
            return fail(QStringLiteral("Formato desconocido: %1").arg(format));
        const int version = root.value("version").toInt(-1);
        if (version != 1)
            return fail(QStringLiteral("Versión de manifiesto no soportada: %1").arg(version));
    } else if (root.value("schemaVersion").toInt(1) > kSchemaVersion) {
        return fail(QStringLiteral("La sesión es de una versión más nueva de la app"));
    }
    if (!root.value("photos").isArray()) return fail(QStringLiteral("«photos» no es una lista"));

    Session s;
    s.id = root.value("id").toString();
    s.name = root.value("name").toString();
    s.createdAt = parseTime(root.value("createdAt"));
    if (root.value("deal").isObject())
        s.deal = business::dealFromJson(root.value("deal").toObject());
    s.origin.profileId = root.value("profileId").toString();
    const QJsonObject createdOn = root.value("createdOn").toObject();
    s.origin.stationId = createdOn.value("stationId").toString();
    s.origin.stationName = createdOn.value("name").toString();

    for (const QJsonValue& v : root.value("missingOnCard").toArray()) {
        const QJsonObject o = v.toObject();
        const int count = o.value("count").toInt(0);
        if (count <= 0) continue;
        s.missing.append({business::cleanName(o.value("camera").toString()),
                          o.value("first").toString().left(kMaxMissingName),
                          o.value("last").toString().left(kMaxMissingName), count});
    }
    if (macV1)
        readMacPhotos(s, root.value("photos").toArray(), skip);
    else
        readSharedPhotos(s, root, skip);
    return s;
}

}  // namespace tetherstudio::SessionManifest
