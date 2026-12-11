// AppController: ajustes y perfiles de estudio.
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QJSValue>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>

#include "app/AppController.h"
#include "app/AppControllerKeys.h"
#include "app/AppIcons.h"
#include "app/Channel.h"
#include "app/ProfileFile.h"
#include "core/util/FolderAccess.h"
#include "core/util/Log.h"

namespace tetherstudio {

using namespace appkeys;

int AppController::cornerRadius() const {
    return std::clamp(settings_->value(QStringLiteral("gallery/cornerRadius"), 6).toInt(), 0, 16);
}

void AppController::setCornerRadius(int radius) {
    const int r = std::clamp(radius, 0, 16);
    if (r == cornerRadius()) return;
    settings().setValue(QStringLiteral("gallery/cornerRadius"), r);
    emit settingsChanged();
}

// La automática es de este puesto («Mis cámaras»), no del perfil.
bool AppController::autoConnect() const { return !deck_->knownCameras().autoSource().isEmpty(); }

void AppController::setAutoConnect(bool on) {
    if (on == autoConnect()) return;
    deck_->setAuto(on ? cameraSource() : deck_->knownCameras().autoSource(), on);
    emit settingsChanged();
}

QVariantList AppController::profiles() const {
    QVariantList out;
    for (const StudioProfile& p : profiles_->all())
        out << QVariantMap{{QStringLiteral("id"), p.id}, {QStringLiteral("name"), p.name}};
    return out;
}

QVariantMap AppController::profile() const {
    const auto active = profiles_->active();
    QVariantMap m = (active ? *active : StudioProfile{}).toMap();
    m.insert(QStringLiteral("active"), active.has_value());
    m.insert(QStringLiteral("name"), studioTitle());
    return m;
}

QColor AppController::accentColor() const {
    const auto p = profiles_->active();
    return QColor::fromRgb(p ? p->accentHex : StudioProfile{}.accentHex);
}

bool AppController::rotateMosaic() const {
    if (const auto p = profiles_->active()) return p->rotateMosaic;
    return settings_->value(kKeyRotateMosaic, true).toBool();
}

void AppController::setRotateMosaic(bool on) {
    if (on == rotateMosaic()) return;
    if (!profiles_->update(QStringLiteral("rotateMosaic"), on))
        settings().setValue(kKeyRotateMosaic, on);
    emit settingsChanged();
}

// El almacén firma los cambios de sync.json con el id de este equipo, y lo que
// cambie otra app con «legacy:<nombre del equipo>».
void AppController::configureStore() {
    store_->setStation(station_->stationId(), station_->name());
    store_->setOlderRoots(olderSessionRoots_);
    store_->setUseTrash(useTrash_);
    station_->setStore(*store_);
}

void AppController::setOlderSessionRoots(const QStringList& roots) {
    olderSessionRoots_ = roots;
    store_->setOlderRoots(roots);
    refreshSessions();
}

bool AppController::exportProfile(const QString& fileOrUrl) {
    const auto active = profiles_->active();
    if (!active) return false;
    QSaveFile out(localPath(fileOrUrl));
    if (!out.open(QIODevice::WriteOnly) || out.write(ProfileFile::write(*active)) < 0 ||
        !out.commit()) {
        setMessage(QStringLiteral("No se pudo guardar el perfil"), out.errorString());
        return false;
    }
    setMessage({}, {});
    return true;
}

QString AppController::brandsDir() {
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/marcas");
}

bool AppController::importProfile(const QString& fileOrUrl) {
    QFile in(localPath(fileOrUrl));
    if (in.size() > ProfileFile::kMaxBytes || !in.open(QIODevice::ReadOnly)) {
        setMessage(QStringLiteral("No se pudo abrir el perfil"),
                   QStringLiteral("El archivo no existe o pasa de 25 MB"));
        return false;
    }
    const auto imported =
        ProfileFile::import(in.read(ProfileFile::kMaxBytes + 1), profiles_.get(), brandsDir());
    if (!imported) {
        setMessage(QStringLiteral("No se pudo importar el perfil"), imported.error());
        return false;
    }
    setMessage({}, {});
    applyAppIcon();
    emit settingsChanged();
    refreshSessions();
    return true;
}

QString AppController::newProfile(const QString& name) {
    const QString id = profiles_->create(name.trimmed().isEmpty() ? studioTitle() : name);
    if (id.isEmpty()) {
        setMessage(tr("No se pueden crear más perfiles"), tr("Elimina alguno que ya no uses"));
        return {};
    }
    applyAppIcon();
    emit settingsChanged();
    refreshSessions();
    return id;
}

void AppController::deleteProfile(const QString& id) {
    if (!profiles_->remove(id)) return;
    applyAppIcon();
    emit settingsChanged();
    refreshSessions();
}

void AppController::selectProfile(const QString& id) {
    if (!profiles_->setActive(id)) return;
    applyAppIcon();
    emit settingsChanged();
    refreshSessions();
}

bool AppController::setProfileValue(const QString& key, const QVariant& value) {
    // Desde QML los arreglos y objetos de JavaScript llegan como QJSValue: se pasan a
    // QVariantList/QVariantMap, que es lo que entiende el perfil (si no, se guardan vacíos).
    QVariant v = value.metaType() == QMetaType::fromType<QJSValue>()
                     ? value.value<QJSValue>().toVariant()
                     : value;
    if (key == QLatin1String("brandImagePath")) {
        const QString s = value.toString();
        v = s.startsWith(QLatin1String("file:")) ? QUrl(s).toLocalFile() : s;
    }
    if (!profiles_->update(key, v)) return false;
    if (key == QLatin1String("appIcon")) applyAppIcon();
    emit settingsChanged();
    return true;
}

QVariantList AppController::accentPalette() const {
    QVariantList out;
    for (const auto& [name, rgb] : StudioProfiles::palette())
        out << QVariantMap{{QStringLiteral("name"), name},
                           {QStringLiteral("color"), QColor::fromRgb(rgb)},
                           {QStringLiteral("hex"), int(rgb)}};
    return out;
}

void AppController::applyAppIcon() {
    // Cambia el icono de la ventana y, en macOS, el del Dock mientras la app está abierta.
    const auto p = profiles_->active();
    if (qobject_cast<QGuiApplication*>(QCoreApplication::instance()))
        QGuiApplication::setWindowIcon(AppIcons::icon(p ? p->appIcon : 1));
}

bool AppController::showAllProfiles() const {
    return settings_->value(kKeyShowAllProfiles, false).toBool();
}

void AppController::setShowAllProfiles(bool on) {
    if (on == showAllProfiles()) return;
    settings().setValue(kKeyShowAllProfiles, on);
    emit settingsChanged();
    refreshSessions();
}

bool AppController::followLatest() const { return settings_->value(kKeyFollow, true).toBool(); }

void AppController::setFollowLatest(bool follow) {
    if (follow == followLatest()) return;
    settings().setValue(kKeyFollow, follow);
    emit settingsChanged();
}

QString AppController::studioTitle() const {
    // Con perfil, su nombre; sin perfil, el título del equipo o «Reveluz Capture by Kg.Encuadre».
    if (const auto p = profiles_->active()) return p->name;
    const QString own = settings_->value(kKeyTitle).toString().trimmed();
    return own.isEmpty() || own == QLatin1String("Estudio")
               ? QStringLiteral("Reveluz Capture by Kg.Encuadre")
               : own;
}

void AppController::setStudioTitle(const QString& title) {
    const QString clean = title.trimmed().left(60);
    if (clean.isEmpty() || clean == studioTitle()) return;
    if (!profiles_->update(QStringLiteral("name"), clean)) settings().setValue(kKeyTitle, clean);
    emit settingsChanged();
}

QString AppController::defaultSessionsRoot() {
    return QStandardPaths::writableLocation(QStandardPaths::PicturesLocation) + QLatin1Char('/') +
           QString::fromLatin1(channel::kSessionsFolder);
}

QString AppController::sessionsRoot() const {
    return settings_->value(kKeyRoot, defaultSessionsRoot()).toString();
}

void AppController::setSessionsRoot(const QString& root) {
    const QString clean =
        QDir::cleanPath(root.startsWith(QLatin1String("file:")) ? QUrl(root).toLocalFile() : root);
    if (clean.isEmpty() || clean == sessionsRoot()) return;
    closeSession();
    if (opened_) return;  // no se pudo guardar: se queda donde estaba
    settings().setValue(kKeyRoot, clean);
    store_ = std::make_unique<SessionStore>(clean);
    configureStore();
    if (checkSessionsRoot()) setMessage({}, {});  // quita el aviso de la carpeta anterior
    updateDestination();
    emit settingsChanged();
    refreshSessions();
}

bool AppController::checkSessionsRoot() {
    const Status ok = FolderAccess::checkWritable(sessionsRoot());
    const bool writable = bool(ok);
    if (!writable) {
        qCWarning(lcSession).noquote() << "carpeta de sesiones bloqueada:" << ok.error();
        setMessage(QStringLiteral("No se puede guardar en la carpeta de sesiones"),
                   ok.error() + QStringLiteral(". ") + FolderAccess::blockedHint());
    }
    if (writable != rootWritable_) {
        rootWritable_ = writable;
        emit settingsChanged();
    }
    return writable;
}

bool AppController::reduceMotion() const {
    return settings_->value(kKeyReduceMotion, false).toBool();
}

void AppController::setReduceMotion(bool reduce) {
    if (reduce == reduceMotion()) return;
    settings().setValue(kKeyReduceMotion, reduce);
    emit settingsChanged();
}

}  // namespace tetherstudio
