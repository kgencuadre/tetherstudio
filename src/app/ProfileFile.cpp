#include "app/ProfileFile.h"

#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUuid>

namespace tetherstudio::ProfileFile {

namespace {

// Claves que nunca salen del equipo: el PIN y la ruta de la imagen. El id sí viaja:
// con él, el mismo perfil se reconoce en los dos puestos.
const QStringList kPrivateKeys{QStringLiteral("pinSalt"), QStringLiteral("pinHash"),
                               QStringLiteral("clientMode"), QStringLiteral("brandImagePath")};
const QStringList kImageTypes{QStringLiteral("png"), QStringLiteral("jpeg"), QStringLiteral("jpg"),
                              QStringLiteral("webp")};

// La imagen se comprueba entera: formato permitido, tamaño acotado y que se pueda leer.
bool validImage(const QByteArray& data, QString* type) {
    QBuffer buffer;
    buffer.setData(data);
    QImageReader reader(&buffer);
    const QString format = QString::fromLatin1(reader.format()).toLower();
    if (!kImageTypes.contains(format)) return false;
    const QSize size = reader.size();
    if (!size.isValid() || size.width() > kMaxImageSide || size.height() > kMaxImageSide)
        return false;
    if (reader.read().isNull()) return false;
    *type = format == QLatin1String("jpeg") ? QStringLiteral("jpg") : format;
    return true;
}

}  // namespace

QByteArray write(const StudioProfile& profile) {
    QVariantMap map = profile.toMap();
    for (const QString& key : kPrivateKeys) map.remove(key);
    QJsonObject root{{QStringLiteral("format"), QLatin1String(kFormat)},
                     {QStringLiteral("version"), kVersion},
                     {QStringLiteral("profile"), QJsonObject::fromVariantMap(map)}};
    QFile brand(profile.brandImagePath);
    if (!profile.brandImagePath.isEmpty() && brand.size() <= kMaxBytes &&
        brand.open(QIODevice::ReadOnly)) {
        const QByteArray data = brand.readAll();
        QString type;
        if (validImage(data, &type))
            root.insert(
                QStringLiteral("brandImage"),
                QJsonObject{{QStringLiteral("type"), type},
                            {QStringLiteral("data"), QString::fromLatin1(data.toBase64())}});
    }
    return QJsonDocument(root).toJson(QJsonDocument::Indented);
}

Result<QString> import(const QByteArray& file, StudioProfiles* profiles, const QString& brandDir) {
    if (file.size() > kMaxBytes) return fail(QStringLiteral("El archivo pasa de 25 MB"));
    QJsonParseError error{};
    const QJsonDocument doc = QJsonDocument::fromJson(file, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject())
        return fail(QStringLiteral("No es un archivo de perfil de Reveluz Capture"));
    const QJsonObject root = doc.object();
    if (root.value(QStringLiteral("format")).toString() != QLatin1String(kFormat))
        return fail(QStringLiteral("No es un archivo de perfil de Reveluz Capture"));
    const int version = root.value(QStringLiteral("version")).toInt(-1);
    if (version > kVersion)
        return fail(QStringLiteral("El perfil es de una versión más nueva de la app"));
    if (version != kVersion)
        return fail(QStringLiteral("El archivo de perfil no tiene una versión válida"));
    QVariantMap map = root.value(QStringLiteral("profile")).toObject().toVariantMap();
    for (const QString& key : kPrivateKeys) map.remove(key);  // aunque vengan, no se usan
    StudioProfile p = StudioProfile::fromMap(map);            // valida y acota todo

    // Imagen de marca: se escribe aquí, nunca se usa una ruta que venga en el archivo.
    const QJsonObject image = root.value(QStringLiteral("brandImage")).toObject();
    const QByteArray data =
        QByteArray::fromBase64(image.value(QStringLiteral("data")).toString().toLatin1());
    QString type;
    p.brandImagePath.clear();
    if (!data.isEmpty() && validImage(data, &type) && QDir().mkpath(brandDir)) {
        const QString path = QDir(brandDir).filePath(
            QUuid::createUuid().toString(QUuid::WithoutBraces) + QLatin1Char('.') + type);
        QFile out(path);
        if (out.open(QIODevice::WriteOnly) && out.write(data) == data.size())
            p.brandImagePath = path;
    }

    // Si el perfil ya estaba, su imagen anterior se reemplaza: se borra después, si es nuestra.
    QString previousImage;
    for (const StudioProfile& existing : profiles->all())
        if (existing.id == p.id) previousImage = existing.brandImagePath;

    const QString id = profiles->merge(p);
    if (id.isEmpty()) {
        if (!p.brandImagePath.isEmpty()) QFile::remove(p.brandImagePath);  // sin huérfanas
        return fail(QStringLiteral("Ya hay 50 perfiles: elimina alguno antes de importar"));
    }
    // Solo una copia que hizo la app en `brandDir`; nunca un logo que el usuario eligió
    // de otra carpeta.
    const QString brandRoot = QDir(brandDir).canonicalPath();
    if (!brandRoot.isEmpty() && !previousImage.isEmpty() && previousImage != p.brandImagePath &&
        QFileInfo(previousImage).canonicalFilePath().startsWith(brandRoot + QLatin1Char('/')))
        QFile::remove(previousImage);
    return id;
}

}  // namespace tetherstudio::ProfileFile
