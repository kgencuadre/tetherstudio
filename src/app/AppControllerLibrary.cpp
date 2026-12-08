// AppController: lista de sesiones, perfiles, fijadas y la bandeja de «Sin sesión».
#include <QDir>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QRegularExpression>
#include <QSysInfo>
#include <QtConcurrent>

#include "app/AppController.h"
#include "app/AppControllerKeys.h"
#include "app/MosaicPlan.h"
#include "core/business/Pricing.h"
#include "core/camera/FolderBackend.h"
#include "core/session/SessionCheck.h"
#include "core/util/AtomicFile.h"
#include "core/util/Log.h"

namespace tetherstudio {

using namespace appkeys;

namespace {

struct SessionsSnapshot {
    QVector<SessionSummary> all;
    QVector<SessionSummary> visible;  ///< las del perfil activo (o todas)
    QVariantList mosaic;
    QVariantList mosaicWall;
};

// Fuera del hilo de la interfaz: lee todos los session.json, se queda con las del
// perfil activo y elige el mosaico entre ellas.
SessionsSnapshot readSessions(const SessionStore& store, const QString& profileId, bool showAll,
                              const QStringList& knownProfileIds) {
    SessionsSnapshot out;
    out.all = store.list();
    for (const SessionSummary& s : std::as_const(out.all))
        if (isVisibleFor(s, profileId, showAll, knownProfileIds)) out.visible << s;
    out.mosaic = mosaic::plan(out.visible);
    out.mosaicWall = mosaic::plan(out.visible, mosaic::kWallTiles);
    return out;
}

}  // namespace

void AppController::refreshSessions() {
    const int generation = ++refreshGeneration_;
    auto* watcher = new QFutureWatcher<SessionsSnapshot>(this);
    connect(watcher, &QFutureWatcherBase::finished, this, [this, watcher, generation] {
        watcher->deleteLater();
        if (generation != refreshGeneration_) return;  // llegó otro más nuevo
        SessionsSnapshot snap = watcher->result();
        QSet<QString> pinned;
        for (const QString& f : settings_->value(kKeyPinned).toStringList()) pinned.insert(f);
        allSessions_ = std::move(snap.all);
        sessions_.setSessions(std::move(snap.visible), pinned);
        mosaic_ = std::move(snap.mosaic);
        mosaicWall_ = std::move(snap.mosaicWall);
        emit sessionsChanged();
    });
    QStringList knownProfiles;
    for (const StudioProfile& p : profiles_->all()) knownProfiles << p.id;
    // El almacén va por copia: el otro hilo no toca el del controlador.
    watcher->setFuture(QtConcurrent::run(&sessionReaders_, readSessions, *store_,
                                         profiles_->activeId(), showAllProfiles(), knownProfiles));
    countInbox();
}

bool AppController::assignProfile(const QString& folder, const QString& profileId) {
    if (client_->locked()) return false;
    const QVector<StudioProfile> all = profiles_->all();
    const bool known = std::any_of(all.cbegin(), all.cend(),
                                   [&](const StudioProfile& p) { return p.id == profileId; });
    if (!known) {
        setMessage(QStringLiteral("Ese perfil ya no existe"), {});
        return false;
    }
    // La sesión abierta se cambia en memoria: releerla del disco le inventaría otro id.
    if (opened_ &&
        QFileInfo(folder).canonicalFilePath() == QFileInfo(opened_->folder).canonicalFilePath()) {
        if (!opened_->session.origin.profileId.isEmpty()) {
            setMessage(QStringLiteral("No se pudo asignar el perfil"),
                       QStringLiteral("La sesión ya tiene perfil"));
            return false;
        }
        opened_->session.origin.profileId = profileId;
        dirty_ = true;
        if (!flush()) return false;  // se reintenta solo; flush avisa si se repite
        refreshSessions();
        return true;
    }
    if (Status assigned = store_->assignProfile(folder, profileId); !assigned) {
        setMessage(QStringLiteral("No se pudo asignar el perfil"), assigned.error());
        return false;
    }
    refreshSessions();
    return true;
}

void AppController::togglePinned(const QString& folder) {
    sessions_.togglePinned(folder);
    settings().setValue(kKeyPinned,
                        QStringList(sessions_.pinned().begin(), sessions_.pinned().end()));
}

void AppController::countInbox() {
    int count = 0;
    for (const QString& name : QDir(inboxDir()).entryList(QDir::Files))
        if (FolderBackend::isImageFile(name)) ++count;
    if (count == inboxCount_) return;
    inboxCount_ = count;
    emit inboxChanged();
}

QString AppController::findInSession(const QByteArray& data) const {
    // La misma foto puede venir con otro nombre (DSC0001-2.JPG): se compara el
    // contenido con todo lo que mide igual en la sesión.
    const QDir photos(opened_->photosDir());
    for (const QFileInfo& f : photos.entryInfoList(QDir::Files | QDir::NoSymLinks)) {
        if (f.size() != data.size()) continue;
        QFile file(f.absoluteFilePath());
        if (file.open(QIODevice::ReadOnly) && file.readAll() == data) return f.absoluteFilePath();
    }
    return {};
}

int AppController::importInbox() {
    if (!opened_) return 0;
    const QDir inbox(inboxDir());
    QFileInfoList files =
        inbox.entryInfoList(QDir::Files | QDir::NoSymLinks, QDir::Time | QDir::Reversed);
    int imported = 0;
    QStringList done;  // se quitan de la bandeja solo cuando la sesión está guardada
    for (const QFileInfo& f : std::as_const(files)) {
        if (!FolderBackend::isImageFile(f.fileName())) continue;
        QFile source(f.absoluteFilePath());
        if (!source.open(QIODevice::ReadOnly)) continue;
        const QByteArray data = source.readAll();
        const bool complete = source.error() == QFileDevice::NoError && data.size() == f.size();
        source.close();
        if (!complete) continue;  // lectura corta: el original se queda en la bandeja
        // Si ya está en la sesión (mismo contenido), solo se quita de la bandeja.
        QString target = findInSession(data);
        if (target.isEmpty()) {
            auto written = AtomicFile::writeNew(opened_->photosDir(), f.fileName(), data);
            if (!written) {
                setMessage(QStringLiteral("No se pudo importar %1").arg(f.fileName()),
                           written.error());
                break;
            }
            target = *written;
        }
        const QString name = QFileInfo(target).fileName();
        if (opened_->session.addPhoto(name, f.lastModified().toUTC())) {
            photos_.photoAppended();
            ++imported;
        }
        done << f.absoluteFilePath();
    }
    if (imported > 0) {
        dirty_ = true;
        awaitingFirstPhoto_ = false;  // ya hay fotos: la siguiente no es la primera
    }
    if (flush()) {
        for (const QString& path : std::as_const(done)) QFile::remove(path);
        if (imported > 0) qCInfo(lcSession) << "importadas de Sin sesión:" << imported;
    }
    countInbox();
    return imported;
}

}  // namespace tetherstudio
