#include "core/camera/GphotoBackend.h"

#include <gphoto2/gphoto2-version.h>
#include <gphoto2/gphoto2.h>

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <algorithm>
#include <cstdlib>
#include <memory>
#include <utility>

#include "core/util/Log.h"

namespace tetherstudio {

namespace {

struct ListDeleter {
    void operator()(CameraList* l) const { gp_list_free(l); }
};
struct FileDeleter {
    void operator()(CameraFile* f) const { gp_file_unref(f); }
};
struct AbilitiesDeleter {
    void operator()(CameraAbilitiesList* a) const { gp_abilities_list_free(a); }
};
struct PortListDeleter {
    void operator()(GPPortInfoList* p) const { gp_port_info_list_free(p); }
};
// Los datos de los eventos se reservan con malloc dentro de libgphoto2.
struct CFreeDeleter {
    void operator()(void* p) const { std::free(p); }
};

using ListPtr = std::unique_ptr<CameraList, ListDeleter>;
using FilePtr = std::unique_ptr<CameraFile, FileDeleter>;
using AbilitiesPtr = std::unique_ptr<CameraAbilitiesList, AbilitiesDeleter>;
using PortListPtr = std::unique_ptr<GPPortInfoList, PortListDeleter>;
using EventDataPtr = std::unique_ptr<void, CFreeDeleter>;

CameraError gpError(int code, const char* operation) {
    return CameraError::fromGphoto(code, QString::fromUtf8(operation));
}

}  // namespace

GphotoBackend::GphotoBackend(CameraInfo fixed)
    : fixed_(std::move(fixed)), context_(gp_context_new()) {
    clock_.start();
}

CameraInfo GphotoBackend::wifiTarget(const QString& ip) {
    return {QString::fromLatin1(kPtpIpModel), QStringLiteral("ptpip:") + ip};
}

GphotoBackend::~GphotoBackend() {
    close();
    if (context_) gp_context_unref(context_);
}

QString GphotoBackend::libraryVersion() {
    const char** v = gp_library_version(GP_VERSION_SHORT);
    return v && v[0] ? QString::fromUtf8(v[0]) : QStringLiteral("desconocida");
}

QString GphotoBackend::useBundledDrivers(const QString& executableDir) {
    if (qEnvironmentVariableIsSet("CAMLIBS") || qEnvironmentVariableIsSet("IOLIBS")) return {};
    // macOS: Contents/MacOS/../PlugIns/libgphoto2 · AppImage: usr/bin/../lib/libgphoto2-drivers
    // · Windows: libgphoto2 junto al .exe
    for (const QString& rel :
         {QStringLiteral("../PlugIns/libgphoto2"), QStringLiteral("../lib/libgphoto2-drivers"),
          QStringLiteral("libgphoto2")}) {
        const QDir base(QDir(executableDir).filePath(rel));
        if (!base.exists(QStringLiteral("camlibs")) || !base.exists(QStringLiteral("iolibs")))
            continue;
        const QString root = base.canonicalPath();
        qputenv("CAMLIBS", QFile::encodeName(root + QStringLiteral("/camlibs")));
        qputenv("IOLIBS", QFile::encodeName(root + QStringLiteral("/iolibs")));
        qCInfo(lcCamera) << "controladores de libgphoto2 incluidos en" << root;
        return root;
    }
    return {};
}

QString GphotoBackend::useBundledTranslations(const QString& executableDir) {
    // macOS: Contents/Resources/locale · AppImage: usr/share/locale · Windows: locale junto al .exe
    for (const QString& rel : {QStringLiteral("../Resources/locale"),
                               QStringLiteral("../share/locale"), QStringLiteral("locale")}) {
        const QDir base(QDir(executableDir).filePath(rel));
        const QStringList languages = base.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        const bool hasCatalog = std::ranges::any_of(languages, [&](const QString& lang) {
            return base.exists(lang + QStringLiteral("/LC_MESSAGES/libgphoto2-6.mo"));
        });
        if (!hasCatalog) continue;
        const QString root = base.canonicalPath();
        const QByteArray encoded = QFile::encodeName(root);
        gp_init_localedir(encoded.constData());
        gp_port_init_localedir(encoded.constData());
        // Los mensajes se leen con QString::fromUtf8 (CameraError).
        gp_message_codeset("UTF-8");
        gp_port_message_codeset("UTF-8");
        qCInfo(lcCamera) << "traducciones de libgphoto2 incluidas en" << root;
        return root;
    }
    return {};
}

QString GphotoBackend::driverSummary() {
    int models = 0;
    int ports = 0;
    CameraAbilitiesList* abilities = nullptr;
    if (gp_abilities_list_new(&abilities) >= GP_OK && abilities) {
        AbilitiesPtr owned(abilities);
        GPContext* context = gp_context_new();
        if (gp_abilities_list_load(abilities, context) >= GP_OK)
            models = std::max(0, gp_abilities_list_count(abilities));
        gp_context_unref(context);
    }
    GPPortInfoList* list = nullptr;
    if (gp_port_info_list_new(&list) >= GP_OK && list) {
        PortListPtr owned(list);
        if (gp_port_info_list_load(list) >= GP_OK)
            ports = std::max(0, gp_port_info_list_count(list));
    }
    return QStringLiteral("%1 modelos · %2 puertos").arg(models).arg(ports);
}

QString GphotoBackend::normalizeName(const QString& cameraName) {
    static const QString prefix = QStringLiteral("capt_");
    return cameraName.startsWith(prefix) && cameraName.size() > prefix.size()
               ? cameraName.mid(prefix.size())
               : cameraName;
}

CameraResult<QVector<CameraInfo>> GphotoBackend::detect() {
    CameraList* raw = nullptr;
    if (const int rc = gp_list_new(&raw); rc < GP_OK) return cameraFail(gpError(rc, "gp_list_new"));
    ListPtr list(raw);
    const int count = gp_camera_autodetect(list.get(), context_);
    if (count < GP_OK) return cameraFail(gpError(count, "detectar cámaras"));

    QVector<CameraInfo> found;
    for (int i = 0; i < count; ++i) {
        const char* model = nullptr;
        const char* port = nullptr;
        if (gp_list_get_name(list.get(), i, &model) < GP_OK || !model ||
            gp_list_get_value(list.get(), i, &port) < GP_OK || !port)
            continue;  // entrada ilegible: no se ofrece una cámara sin modelo o puerto
        found.push_back({QString::fromUtf8(model), QString::fromUtf8(port)});
    }
    return found;
}

CameraResult<CameraInfo> GphotoBackend::open(const CameraInfo& requested, OpenMode mode) {
    close();
    CameraInfo target = requested.model.isEmpty() ? fixed_ : requested;
    if (target.model.isEmpty()) {
        auto cameras = detect();
        if (!cameras) return cameraFail(cameras.error());
        if (cameras->isEmpty()) return cameraFail(gpError(GP_ERROR_MODEL_NOT_FOUND, "conectar"));
        target = cameras->first();
    }

    lastPort_ = target.port;
    Camera* camera = nullptr;
    if (const int rc = gp_camera_new(&camera); rc < GP_OK)
        return cameraFail(gpError(rc, "gp_camera_new"));
    auto release = [&camera] {
        gp_camera_unref(camera);
        camera = nullptr;
    };

    // Cada paso se comprueba: un fallo al cargar camlibs/iolibs se informa como
    // tal y no como «modelo no encontrado».
    auto failWith = [&release](int rc, const char* op) {
        release();
        return cameraFail(gpError(rc, op));
    };

    CameraAbilitiesList* rawAbilities = nullptr;
    if (const int rc = gp_abilities_list_new(&rawAbilities); rc < GP_OK || !rawAbilities)
        return failWith(rc < GP_OK ? rc : GP_ERROR_NO_MEMORY, "gp_abilities_list_new");
    AbilitiesPtr abilities(rawAbilities);
    if (const int rc = gp_abilities_list_load(abilities.get(), context_); rc < GP_OK)
        return failWith(rc, "cargar controladores de cámara");
    const QByteArray model = target.model.toUtf8();
    const int modelIndex = gp_abilities_list_lookup_model(abilities.get(), model.constData());
    if (modelIndex < GP_OK) return failWith(modelIndex, "modelo");
    CameraAbilities a{};
    if (const int rc = gp_abilities_list_get_abilities(abilities.get(), modelIndex, &a); rc < GP_OK)
        return failWith(rc, "leer modelo");
    if (const int rc = gp_camera_set_abilities(camera, a); rc < GP_OK)
        return failWith(rc, "configurar modelo");

    GPPortInfoList* rawPorts = nullptr;
    if (const int rc = gp_port_info_list_new(&rawPorts); rc < GP_OK || !rawPorts)
        return failWith(rc < GP_OK ? rc : GP_ERROR_NO_MEMORY, "gp_port_info_list_new");
    PortListPtr ports(rawPorts);
    if (const int rc = gp_port_info_list_load(ports.get()); rc < GP_OK)
        return failWith(rc, "cargar controladores de puerto");
    const QByteArray port = target.port.toUtf8();
    const int portIndex = gp_port_info_list_lookup_path(ports.get(), port.constData());
    if (portIndex < GP_OK) return failWith(portIndex, "puerto");
    GPPortInfo info{};
    if (const int rc = gp_port_info_list_get_info(ports.get(), portIndex, &info); rc < GP_OK)
        return failWith(rc, "leer puerto");
    if (const int rc = gp_camera_set_port_info(camera, info); rc < GP_OK)
        return failWith(rc, "configurar puerto");

    if (const int rc = gp_camera_init(camera, context_); rc < GP_OK) {
        release();
        return cameraFail(
            CameraError::forConnect(rc, target.port.startsWith(QLatin1String("ptpip:"))));
    }
    camera_ = camera;
    // Avisos de arranque. Tras un corte, las fotos que esperan en la cámara son de
    // esta sesión y entran; en una conexión nueva, lo que ya estaba no se importa.
    const bool recover = mode == OpenMode::Recover && target.model == lastModel_;
    lastModel_ = target.model;
    const qsizetype before = drained_.size();
    drainEvents(200, recover);
    if (recover)
        qCInfo(lcCamera) << "reconexión:" << drained_.size() - before
                         << "fotos recuperadas al abrir; el resto entra al sondear";
    return target;
}

bool GphotoBackend::resetLink() {
    if (!lastPort_.startsWith(QLatin1String("usb:"))) return false;  // Wi-Fi: no hay cable
    close();
    GPPortInfoList* rawPorts = nullptr;
    if (gp_port_info_list_new(&rawPorts) < GP_OK || !rawPorts) return false;
    PortListPtr ports(rawPorts);
    if (gp_port_info_list_load(ports.get()) < GP_OK) return false;
    const QByteArray path = lastPort_.toUtf8();
    const int index = gp_port_info_list_lookup_path(ports.get(), path.constData());
    GPPortInfo info{};
    if (index < GP_OK || gp_port_info_list_get_info(ports.get(), index, &info) < GP_OK) {
        qCInfo(lcCamera) << "no se puede reiniciar" << lastPort_ << ": ya no está en el bus";
        return false;
    }
    GPPort* port = nullptr;
    if (gp_port_new(&port) < GP_OK || !port) return false;
    int rc = gp_port_set_info(port, info);
    if (rc >= GP_OK) rc = gp_port_open(port);
    if (rc >= GP_OK) {
        rc = gp_port_reset(port);
        gp_port_close(port);
    }
    gp_port_free(port);
    if (rc < GP_OK) {
        qCWarning(lcCamera).noquote() << "no se pudo reiniciar" << lastPort_ << ":"
                                      << gpError(rc, "reiniciar USB").toString();
        return false;
    }
    qCInfo(lcCamera) << "puerto USB reiniciado" << lastPort_;
    return true;
}

void GphotoBackend::close() {
    pending_.clear();  // drained_ se conserva: ya están descargadas y salen al reconectar
    pendingError_.reset();
    if (!camera_) return;
    // Un fallo al salir no tiene remedio: la cámara se libera igualmente.
    gp_camera_exit(camera_, context_);
    gp_camera_unref(camera_);
    camera_ = nullptr;
}

CameraResult<IncomingPhoto> GphotoBackend::download(const QString& folder, const QString& name) {
    CameraFile* raw = nullptr;
    if (const int rc = gp_file_new(&raw); rc < GP_OK) return cameraFail(gpError(rc, "gp_file_new"));
    FilePtr file(raw);
    const QByteArray f = folder.toUtf8();
    const QByteArray n = name.toUtf8();
    if (const int rc = gp_camera_file_get(camera_, f.constData(), n.constData(),
                                          GP_FILE_TYPE_NORMAL, file.get(), context_);
        rc < GP_OK)
        return cameraFail(gpError(rc, "descargar foto"));

    const char* data = nullptr;
    unsigned long size = 0;
    if (const int rc = gp_file_get_data_and_size(file.get(), &data, &size); rc < GP_OK)
        return cameraFail(gpError(rc, "leer foto"));
    if (!data || size == 0)
        return cameraFail(CameraError::make(CameraError::Kind::Io,
                                            QStringLiteral("La cámara entregó %1 vacía").arg(name),
                                            QStringLiteral("Se volverá a intentar.")));
    return IncomingPhoto{normalizeName(name), QByteArray(data, static_cast<qsizetype>(size)),
                         QDateTime::currentDateTimeUtc()};
}

void GphotoBackend::takeNow(const QString& folder, const QString& name,
                            QVector<IncomingPhoto>& out) {
    qCInfo(lcCamera).noquote() << "aviso de foto nueva" << folder + "/" + name;
    auto photo = download(folder, name);
    if (photo) {
        out.push_back(std::move(*photo));
        return;
    }
    qCWarning(lcCamera).noquote() << "descarga fallida" << folder + "/" + name
                                  << "intento 1 :" << photo.error().toString();
    pending_.push_back({folder, name, 1, clock_.elapsed() + kRetryDelaysMs.front()});
}

void GphotoBackend::fetchPending(QVector<IncomingPhoto>& out) {
    QVector<PendingFile> retry;
    for (PendingFile& file : pending_) {
        if (clock_.elapsed() < file.notBeforeMs) {
            retry.push_back(file);  // aún no toca
            continue;
        }
        auto photo = download(file.folder, file.name);
        if (photo) {
            out.push_back(std::move(*photo));
            continue;
        }
        qCWarning(lcCamera).noquote()
            << "descarga fallida" << file.folder + "/" + file.name << "intento" << file.attempts + 1
            << ":" << photo.error().toString();
        if (++file.attempts < kMaxDownloadAttempts) {
            file.notBeforeMs = clock_.elapsed() + kRetryDelaysMs.at(std::size_t(file.attempts - 1));
            retry.push_back(file);
            continue;
        }
        CameraError e = photo.error();
        e.message = QStringLiteral("No se pudo descargar %1 tras %2 intentos: %3")
                        .arg(normalizeName(file.name))
                        .arg(kMaxDownloadAttempts)
                        .arg(e.message);
        e.hint = QStringLiteral("La foto sigue en la tarjeta de la cámara; impórtala desde ahí.");
        e.kind = CameraError::Kind::PhotoLost;
        pendingError_ = e;
    }
    pending_ = std::move(retry);
}

CameraResult<QVector<IncomingPhoto>> GphotoBackend::poll(int timeoutMs) {
    if (!camera_) return cameraFail(gpError(GP_ERROR_MODEL_NOT_FOUND, "esperar fotos"));
    if (pendingError_) {
        const CameraError e = *pendingError_;
        pendingError_.reset();
        return cameraFail(e);
    }

    // Primero lo descargado al vaciar avisos y lo pendiente de sondeos anteriores.
    QVector<IncomingPhoto> photos = std::exchange(drained_, {});
    fetchPending(photos);

    int wait = photos.isEmpty() && pending_.isEmpty() ? timeoutMs : 10;
    // Tras el primer aviso se siguen leyendo los que ya están en cola, sin
    // esperar, para no atrasarse en ráfagas.
    for (int i = 0; i < kMaxEventsPerPoll; ++i) {
        CameraEventType type{};
        void* rawData = nullptr;
        const int rc = gp_camera_wait_for_event(camera_, wait, &type, &rawData, context_);
        EventDataPtr data(rawData);
        if (rc < GP_OK) {
            // El error no se pierde: si ya hay fotos, se entrega en el próximo sondeo.
            // Nunca tapa el aviso de una foto perdida, que es más importante.
            if (!pendingError_) pendingError_ = gpError(rc, "esperar fotos");
            break;
        }
        if (type == GP_EVENT_TIMEOUT) break;
        if (type == GP_EVENT_FILE_ADDED && data) {
            const auto* path = static_cast<const CameraFilePath*>(data.get());
            takeNow(QString::fromUtf8(path->folder), QString::fromUtf8(path->name), photos);
        }
        wait = 10;
    }

    if (photos.isEmpty() && pendingError_) {
        const CameraError e = *pendingError_;
        pendingError_.reset();
        return cameraFail(e);
    }
    return photos;
}

int GphotoBackend::drainEvents(int quietMs, bool keepFiles, const QString& alreadyHave) {
    int drained = 0;
    QElapsedTimer limit;
    limit.start();
    while (camera_ && limit.elapsed() < kMaxDrainMs) {
        CameraEventType type{};
        void* rawData = nullptr;
        const int rc = gp_camera_wait_for_event(camera_, quietMs, &type, &rawData, context_);
        EventDataPtr data(rawData);
        // El aviso tardío de la a7C acaba aquí como error 0x2009 (F0, hallazgo 3).
        if (rc < GP_OK || type == GP_EVENT_TIMEOUT) break;
        ++drained;
        if (keepFiles && type == GP_EVENT_FILE_ADDED && data) {
            const auto* path = static_cast<const CameraFilePath*>(data.get());
            const QString name = QString::fromUtf8(path->name);
            // Una foto hecha con el botón de la cámara durante el vaciado no se pierde.
            if (normalizeName(name) != normalizeName(alreadyHave))
                takeNow(QString::fromUtf8(path->folder), name, drained_);
        }
    }
    return drained;
}

std::optional<QDateTime> GphotoBackend::clock() {
    if (!camera_) return std::nullopt;
    CameraWidget* widget = nullptr;
    if (gp_camera_get_single_config(camera_, "datetime", &widget, context_) < GP_OK || !widget)
        return std::nullopt;
    std::optional<QDateTime> result;
    CameraWidgetType type{};
    gp_widget_get_type(widget, &type);
    if (type == GP_WIDGET_DATE) {
        int seconds = 0;
        if (gp_widget_get_value(widget, &seconds) >= GP_OK && seconds > 0)
            result = QDateTime::fromSecsSinceEpoch(seconds);
    } else if (type == GP_WIDGET_TEXT) {
        // PTP DateTime en texto: «AAAAMMDDThhmmss», a veces con «.s» o zona detrás.
        const char* text = nullptr;
        if (gp_widget_get_value(widget, &text) >= GP_OK && text) {
            const QDateTime parsed = QDateTime::fromString(QString::fromLatin1(text).left(15),
                                                           QStringLiteral("yyyyMMdd'T'HHmmss"));
            if (parsed.isValid()) result = parsed;
        }
    }
    gp_widget_free(widget);
    return result;
}

std::optional<double> GphotoBackend::numberSetting(const char* name) {
    CameraWidget* widget = nullptr;
    if (gp_camera_get_single_config(camera_, name, &widget, context_) < GP_OK || !widget)
        return std::nullopt;
    std::optional<double> result;
    CameraWidgetType type{};
    gp_widget_get_type(widget, &type);
    if (type == GP_WIDGET_RANGE) {
        float value = 0;
        if (gp_widget_get_value(widget, &value) >= GP_OK) result = double(value);
    } else if (type == GP_WIDGET_TEXT || type == GP_WIDGET_RADIO || type == GP_WIDGET_MENU) {
        const char* text = nullptr;
        if (gp_widget_get_value(widget, &text) >= GP_OK && text) {
            bool ok = false;
            const double value =
                QString::fromLatin1(text).remove(QLatin1Char('%')).trimmed().toDouble(&ok);
            if (ok) result = value;
        }
    }
    gp_widget_free(widget);
    return result;
}

CameraPower GphotoBackend::power() {
    if (!camera_) return {};
    constexpr double kMaxShots = 1'000'000;  // más es un valor sin sentido
    CameraPower power;
    if (const auto battery = numberSetting("batterylevel"); battery && *battery >= 0 && *battery <= 100)
        power.battery = int(*battery);
    if (const auto shots = numberSetting("d249"); shots && *shots >= 0 && *shots < kMaxShots)
        power.shotsLeft = int(*shots);
    return power;
}

CameraResult<IncomingPhoto> GphotoBackend::capture() {
    if (!camera_) return cameraFail(gpError(GP_ERROR_MODEL_NOT_FOUND, "disparar"));
    CameraFilePath path{};
    if (const int rc = gp_camera_capture(camera_, GP_CAPTURE_IMAGE, &path, context_); rc < GP_OK)
        return cameraFail(gpError(rc, "disparar"));
    const QString folder = QString::fromUtf8(path.folder);
    const QString name = QString::fromUtf8(path.name);
    auto photo = download(folder, name);
    if (!photo) {
        // El obturador ya se disparó: la descarga se reintenta en el siguiente sondeo.
        pending_.push_back({folder, name, 1, clock_.elapsed() + kRetryDelaysMs.front()});
        CameraError e = photo.error();
        e.hint =
            QStringLiteral("Se volverá a intentar la descarga de %1.").arg(normalizeName(name));
        photo = cameraFail(e);
    }
    // La a7C repite tarde el aviso del objeto ya transferido (F0, hallazgo 3).
    drainEvents(300, true, name);
    return photo;
}

}  // namespace tetherstudio
