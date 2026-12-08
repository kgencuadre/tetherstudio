#include "core/update/ReleaseInfo.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace tetherstudio::update {

namespace {

const QString kZipSuffix = QStringLiteral("-win64.zip");
const QString kSumSuffix = QStringLiteral(".sha256");
const QString kDigestPrefix = QStringLiteral("sha256:");
constexpr qsizetype kSha256HexLength = 64;

/// Un nombre de asset que no puede salir de la carpeta de descarga.
bool isPlainName(const QString& name) {
    return !name.isEmpty() && !name.contains(u'/') && !name.contains(u'\\') &&
           !name.contains(QStringLiteral("..")) && !name.contains(u':');
}

bool isSha256Hex(const QString& text) {
    if (text.size() != kSha256HexLength) return false;
    for (const QChar c : text)
        if (!((c >= u'0' && c <= u'9') || (c >= u'a' && c <= u'f'))) return false;
    return true;
}

/// La huella del campo `digest` («sha256:…»); vacía si no la trae.
Result<QString> digestOf(const QJsonObject& asset) {
    const QString digest = asset.value(QStringLiteral("digest")).toString();
    if (digest.isEmpty()) return QString();
    if (!digest.startsWith(kDigestPrefix))
        return fail(QStringLiteral("Huella de tipo desconocido: «%1»").arg(digest));
    const QString hex = digest.mid(kDigestPrefix.size()).toLower();
    if (!isSha256Hex(hex)) return fail(QStringLiteral("Huella SHA-256 mal formada"));
    return hex;
}

QUrl downloadUrl(const QJsonObject& asset) {
    return QUrl(asset.value(QStringLiteral("browser_download_url")).toString(), QUrl::StrictMode);
}

Result<QJsonObject> releaseObject(const QByteArray& json) {
    QJsonParseError error{};
    const QJsonDocument doc = QJsonDocument::fromJson(json, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject())
        return fail(QStringLiteral("La respuesta de GitHub no es un release: %1").arg(error.errorString()));
    const QJsonObject release = doc.object();
    if (release.value(QStringLiteral("draft")).toBool())
        return fail(QStringLiteral("El release es un borrador"));
    if (release.value(QStringLiteral("prerelease")).toBool())
        return fail(QStringLiteral("El release es una versión previa"));
    return release;
}

/// Toma el primer `*-win64.zip` y, si existe, su `<zip>.sha256`.
Status readAssets(const QJsonArray& assets, ReleaseInfo& info) {
    for (const QJsonValue& value : assets) {
        const QJsonObject asset = value.toObject();
        const QString name = asset.value(QStringLiteral("name")).toString();
        if (!name.endsWith(kZipSuffix, Qt::CaseInsensitive)) continue;
        if (!isPlainName(name)) return fail(QStringLiteral("Asset con ruta: «%1»").arg(name));
        const QUrl url = downloadUrl(asset);
        if (!url.isValid() || url.scheme() != QStringLiteral("https"))
            return fail(QStringLiteral("El asset «%1» no se descarga por HTTPS").arg(name));
        const auto digest = digestOf(asset);
        if (!digest) return fail(digest.error());
        info.zipName = name;
        info.zipUrl = url;
        info.zipSize = asset.value(QStringLiteral("size")).toInteger();
        info.sha256 = *digest;
        break;
    }
    if (info.zipName.isEmpty()) return fail(QStringLiteral("El release no trae un ZIP de Windows"));
    if (!info.sha256.isEmpty()) return {};
    for (const QJsonValue& value : assets) {
        const QJsonObject asset = value.toObject();
        if (asset.value(QStringLiteral("name")).toString() != info.zipName + kSumSuffix) continue;
        const QUrl url = downloadUrl(asset);
        if (url.isValid() && url.scheme() == QStringLiteral("https")) info.sha256Url = url;
    }
    return {};
}

}  // namespace

Result<ReleaseInfo> ReleaseInfo::parse(const QByteArray& json) {
    const auto release = releaseObject(json);
    if (!release) return fail(release.error());
    const auto version = Version::parse(release->value(QStringLiteral("tag_name")).toString());
    if (!version) return fail(version.error());
    ReleaseInfo info;
    info.version = *version;
    info.notes = release->value(QStringLiteral("body")).toString();
    info.pageUrl = QUrl(release->value(QStringLiteral("html_url")).toString());
    const Status assets = readAssets(release->value(QStringLiteral("assets")).toArray(), info);
    if (!assets) return fail(assets.error());
    return info;
}

}  // namespace tetherstudio::update
