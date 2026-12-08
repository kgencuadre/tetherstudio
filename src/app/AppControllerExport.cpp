// AppController: exportar, mostrar archivos, portapapeles y EXIF.
#include <QClipboard>
#include <QDesktopServices>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QGuiApplication>
#include <QImageReader>
#include <QLocale>
#include <QUrl>
#include <QUrlQuery>
#include <QtConcurrent>

#include "app/AppController.h"
#include "app/AppControllerKeys.h"
#include "core/export/SelectionExport.h"
#include "core/media/ExifReader.h"
#include "core/util/AtomicFile.h"
#include "core/util/Log.h"

namespace tetherstudio {

using namespace appkeys;

namespace {

QString humanSize(qint64 bytes) {
    return QLocale().formattedDataSize(bytes, 1, QLocale::DataSizeTraditionalFormat);
}

}  // namespace

QString AppController::exportText(int what, int files, int format) const {
    if (!opened_) return {};
    SelectionExport::Options o;
    o.filter = what == 1   ? PhotoFilter::Rated
               : what == 2 ? PhotoFilter::PickedOrRated
                           : PhotoFilter::Picked;
    o.extension = files == 1   ? SelectionExport::Extension::Arw
                  : files == 2 ? SelectionExport::Extension::JpgAndArw
                  : files == 3 ? SelectionExport::Extension::None
                               : SelectionExport::Extension::Jpg;
    o.format = format == 1 ? SelectionExport::Format::Comma : SelectionExport::Format::Lines;
    return SelectionExport::build(opened_->session, o);
}

QString AppController::localPath(const QString& fileOrUrl) const {
    return fileOrUrl.startsWith(QLatin1String("file:")) ? QUrl(fileOrUrl).toLocalFile() : fileOrUrl;
}

QString AppController::exportFolder() const {
    const QString last = settings_->value(kKeyExportDir).toString();
    if (!last.isEmpty() && QFileInfo(last).isDir()) return last;
    return opened_ ? opened_->folder : sessionsRoot();
}

bool AppController::saveText(const QString& fileOrUrl, const QString& text) {
    const QString path = localPath(fileOrUrl);
    if (path.isEmpty()) return false;
    if (auto written = AtomicFile::write(path, text.toUtf8()); !written) {
        setMessage(QStringLiteral("No se pudo guardar la lista"), written.error());
        return false;
    }
    settings().setValue(kKeyExportDir, QFileInfo(path).absolutePath());
    return true;
}

bool AppController::exportPhoto(const QString& file, const QString& fileOrUrl) {
    if (!opened_ || !opened_->session.photo(file)) return false;
    const QString source = opened_->photoPath(file);
    const QString target = localPath(fileOrUrl);
    if (target.isEmpty()) return false;
    if (QFileInfo(target).absoluteFilePath() == QFileInfo(source).absoluteFilePath() ||
        QFileInfo(target).canonicalFilePath() == QFileInfo(source).canonicalFilePath()) {
        setMessage(QStringLiteral("No se puede exportar una foto sobre sí misma"), {});
        return false;
    }
    QFile in(source);
    if (!in.open(QIODevice::ReadOnly)) {
        setMessage(QStringLiteral("No se pudo leer %1").arg(file), in.errorString());
        return false;
    }
    // QSaveFile: si la copia falla, el archivo que ya había en el destino sigue intacto.
    if (auto written = AtomicFile::write(target, in.readAll()); !written) {
        setMessage(QStringLiteral("No se pudo exportar %1").arg(file), written.error());
        return false;
    }
    qCInfo(lcSession) << "foto exportada:" << file << "→" << target;
    return true;
}

void AppController::revealPhoto(const QString& file) {
    if (opened_) revealFile(opened_->photoPath(file));
}

void AppController::copyText(const QString& text) {
    if (auto* clipboard = QGuiApplication::clipboard()) clipboard->setText(text);
}

void AppController::emailText(const QString& text) {
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("subject"),
                       QStringLiteral("Selección · %1").arg(sessionName()));
    query.addQueryItem(QStringLiteral("body"), text);
    QUrl url(QStringLiteral("mailto:"));
    url.setQuery(query);
    QDesktopServices::openUrl(url);
}

void AppController::revealSession() {
    if (opened_) QDesktopServices::openUrl(QUrl::fromLocalFile(opened_->folder));
}

void AppController::revealFile(const QString& path) {
    if (!path.isEmpty())
        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
}

void AppController::requestExif(const QString& path) {
    // La cámara se toma aquí, en el hilo de la interfaz: la sesión no se lee desde otro hilo.
    QString camera;
    if (const QFileInfo file(path); samePhotosDir(file.absolutePath()))
        if (const Photo* photo = opened_->session.photo(file.fileName())) camera = photo->camera;
    auto* watcher = new QFutureWatcher<QVariantMap>(this);
    connect(watcher, &QFutureWatcherBase::finished, this, [this, watcher, path] {
        emit exifReady(path, watcher->result());
        watcher->deleteLater();
    });
    watcher->setFuture(QtConcurrent::run([path, camera] {
        QVariantMap m;
        const QFileInfo info(path);
        if (!camera.isEmpty()) m[QStringLiteral("camera")] = camera;
        m[QStringLiteral("file")] = info.fileName();
        m[QStringLiteral("size")] = humanSize(info.size());
        const QSize dims = QImageReader(path).size();
        if (dims.isValid())
            m[QStringLiteral("dimensions")] =
                QStringLiteral("%1 × %2").arg(dims.width()).arg(dims.height());
        if (auto exif = ExifReader::read(path)) {
            m[QStringLiteral("exposure")] = exif->exposureText();
            m[QStringLiteral("aperture")] = exif->apertureText();
            m[QStringLiteral("iso")] = exif->isoText();
            m[QStringLiteral("focal")] = exif->focalText();
            m[QStringLiteral("lens")] = exif->lens;
            m[QStringLiteral("model")] = exif->model;
            if (exif->takenAt.isValid())
                m[QStringLiteral("taken")] =
                    QLocale().toString(exif->takenAt, QLocale::ShortFormat);
        }
        return m;
    }));
}

}  // namespace tetherstudio
