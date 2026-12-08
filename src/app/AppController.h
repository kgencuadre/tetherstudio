#pragma once

#include <QColor>
#include <QObject>
#include <QSettings>
#include <QStringList>
#include <QTemporaryDir>
#include <QThreadPool>
#include <QTimer>
#include <QUrl>
#include <QVariantMap>
#include <functional>
#include <memory>
#include <optional>

#include "app/CameraDeck.h"
#include "app/ClientModeController.h"
#include "app/DealController.h"
#include "app/MosaicSettings.h"
#include "app/StationController.h"
#include "app/PhotoModel.h"
#include "app/SessionListModel.h"
#include "app/StudioProfiles.h"
#include "app/TaildropController.h"
#include "app/WifiCameraTracker.h"
#include "core/camera/CameraHub.h"
#include "core/camera/CameraWorker.h"
#include "core/network/NetworkDiscovery.h"
#include "core/session/SessionStore.h"

class TstAppSession;  // prueba (tests/tst_app_session.cpp)

namespace tetherstudio {

/// Puente entre QML y el núcleo. Vive en el hilo de la interfaz; la cámara
/// trabaja en su hilo a través de CameraHub (un CameraController por cámara).
class AppController : public QObject {
    Q_OBJECT
    // Cámara
    Q_PROPERTY(QString cameraState READ cameraState NOTIFY cameraChanged)
    Q_PROPERTY(QString cameraModel READ cameraModel NOTIFY cameraChanged)
    /// «usb», «wifi:<ip>» o «folder:<ruta>». El modo demostración va aparte.
    Q_PROPERTY(QString cameraSource READ cameraSource WRITE setCameraSource NOTIFY settingsChanged)
    Q_PROPERTY(bool demoMode READ demoMode WRITE setDemoMode NOTIFY settingsChanged)
    Q_PROPERTY(QString wifiCameraName READ wifiCameraName NOTIFY settingsChanged)
    /// Windows: hay una Sony por USB sin WinUSB; la interfaz enseña la guía de Zadig.
    Q_PROPERTY(bool needsUsbDriver READ needsUsbDriver NOTIFY usbDriverChanged)
    Q_PROPERTY(bool zadigAvailable READ zadigAvailable CONSTANT)
    Q_PROPERTY(bool homeMessageVisible READ homeMessageVisible NOTIFY homeMessageChanged)
    Q_PROPERTY(QString message READ message NOTIFY messageChanged)
    Q_PROPERTY(QString hint READ hint NOTIFY messageChanged)
    /// El aviso en pantalla es del enlace con una cámara: en la sesión lo cuenta
    /// la pastilla de esa cámara, arriba, y no se repite abajo.
    Q_PROPERTY(bool messageAboutLink READ messageAboutLink NOTIFY messageChanged)
    // Sesión
    Q_PROPERTY(bool sessionOpen READ sessionOpen NOTIFY sessionChanged)
    Q_PROPERTY(bool sessionsRootWritable READ sessionsRootWritable NOTIFY settingsChanged)
    Q_PROPERTY(QString sessionName READ sessionName NOTIFY sessionChanged)
    Q_PROPERTY(QString sessionFolder READ sessionFolder NOTIFY sessionChanged)
    Q_PROPERTY(QString lastFile READ lastFile NOTIFY lastFileChanged)
    Q_PROPERTY(tetherstudio::PhotoModel* photos READ photos CONSTANT)
    Q_PROPERTY(tetherstudio::SessionListModel* sessions READ sessions CONSTANT)
    Q_PROPERTY(tetherstudio::TaildropController* taildrop READ taildrop CONSTANT)
    Q_PROPERTY(tetherstudio::DealController* deal READ deal CONSTANT)
    Q_PROPERTY(tetherstudio::ClientModeController* client READ client CONSTANT)
    Q_PROPERTY(tetherstudio::MosaicSettings* mosaicLook READ mosaicLook CONSTANT)
    /// Identidad de este equipo en el estudio: id, nombre y color.
    Q_PROPERTY(tetherstudio::StationController* station READ station CONSTANT)
    /// Varias cámaras: las conectadas y «Mis cámaras» de este puesto.
    Q_PROPERTY(tetherstudio::CameraDeck* cameraDeck READ cameraDeck CONSTANT)
    /// Turnos del mosaico de Inicio (ver mosaic::plan).
    Q_PROPERTY(QVariantList mosaic READ mosaic NOTIFY sessionsChanged)
    /// Los mismos turnos con más fotos, para el mosaico a pantalla completa.
    Q_PROPERTY(QVariantList mosaicWall READ mosaicWall NOTIFY sessionsChanged)
    // Ajustes
    Q_PROPERTY(QString studioTitle READ studioTitle WRITE setStudioTitle NOTIFY settingsChanged)
    Q_PROPERTY(QString sessionsRoot READ sessionsRoot WRITE setSessionsRoot NOTIFY settingsChanged)
    Q_PROPERTY(bool reduceMotion READ reduceMotion WRITE setReduceMotion NOTIFY settingsChanged)
    /// «Última» (CAP-12): cada foto nueva pasa a ser la actual, también en el visor.
    Q_PROPERTY(bool followLatest READ followLatest WRITE setFollowLatest NOTIFY settingsChanged)
    /// Inicio muestra las sesiones de todos los perfiles, no solo las del activo.
    /// Es del equipo, no del perfil.
    Q_PROPERTY(
        bool showAllProfiles READ showAllProfiles WRITE setShowAllProfiles NOTIFY settingsChanged)
    Q_PROPERTY(bool autoConnect READ autoConnect WRITE setAutoConnect NOTIFY settingsChanged)
    /// Redondeo de las esquinas de las miniaturas, 0–16 px (CAP-81). Del equipo, no del perfil.
    Q_PROPERTY(int cornerRadius READ cornerRadius WRITE setCornerRadius NOTIFY settingsChanged)
    // Perfiles de estudio (CAP-80). Sin perfil activo, valores por defecto.
    Q_PROPERTY(QVariantList profiles READ profiles NOTIFY settingsChanged)
    Q_PROPERTY(QString activeProfileId READ activeProfileId NOTIFY settingsChanged)
    Q_PROPERTY(QVariantMap profile READ profile NOTIFY settingsChanged)
    Q_PROPERTY(QColor accentColor READ accentColor NOTIFY settingsChanged)
    Q_PROPERTY(bool rotateMosaic READ rotateMosaic WRITE setRotateMosaic NOTIFY settingsChanged)
    // Tipografía resuelta: la libre si está instalada o incluida, si no una del sistema.
    Q_PROPERTY(QString displayFont READ displayFont CONSTANT)
    Q_PROPERTY(QString uiFont READ uiFont CONSTANT)
    // Robustez
    Q_PROPERTY(int pendingPhotos READ pendingPhotos NOTIFY pendingChanged)
    /// Por qué esperan las fotos (disco lleno…): el aviso grande de la ventana.
    Q_PROPERTY(QString pendingReason READ pendingReason NOTIFY pendingChanged)
    /// Las que esperaban ya se guardaron: «hay espacio otra vez», unos segundos.
    Q_PROPERTY(bool pendingRecovered READ pendingRecovered NOTIFY pendingChanged)
    /// Fotos que la cámara numeró y no llegaron (quedaron en la tarjeta); vacío si no hay.
    Q_PROPERTY(QString missingNotice READ missingNotice NOTIFY missingChanged)
    /// «<dispositivo> eligió N y calificó M»: cambios de un móvil en la sesión abierta, unos segundos.
    Q_PROPERTY(QString deviceNotice READ deviceNotice NOTIFY deviceNoticeChanged)
    Q_PROPERTY(int inboxCount READ inboxCount NOTIFY inboxChanged)

public:
    using BackendFactory = std::function<std::unique_ptr<CameraBackend>(const QString& source)>;

    /// `settings` puede ser nullptr (ajustes del usuario). `factory` crea el
    /// backend para «usb», «mock» o «folder:<ruta>».
    AppController(BackendFactory factory, QSettings* settings = nullptr, QObject* parent = nullptr);
    ~AppController() override;

    /// Backend por defecto de la app.
    static std::unique_ptr<CameraBackend> defaultBackend(const QString& source);

    QString cameraState() const;
    QString cameraModel() const;
    QString cameraSource() const;
    void setCameraSource(const QString& source);
    bool demoMode() const;
    void setDemoMode(bool demo);
    QString wifiCameraName() const;
    /// Si Inicio enseña el aviso actual: no, cuando habla de una cámara que no está
    /// en su lista (la automática apagada); en la sesión sí se dice.
    bool homeMessageVisible() const;
    /// Las cámaras que se anuncian ahora en la red: ip, name y manufacturer.
    QVariantList networkCameras() const;
    /// El buscador de la red (las pruebas le dan anuncios).
    NetworkDiscovery* networkDiscovery() { return &discovery_; }
    /// Lo que de verdad se abre: «mock» con el modo demostración, si no cameraSource().
    QString effectiveSource() const;
    QString message() const { return message_; }
    QString hint() const { return hint_; }
    bool messageAboutLink() const;

    bool sessionOpen() const { return opened_.has_value(); }
    /// false si la carpeta de sesiones no acepta escrituras (p. ej. bloqueada por Windows).
    bool sessionsRootWritable() const { return rootWritable_; }
    QString sessionName() const { return opened_ ? opened_->session.name : QString(); }
    QString sessionFolder() const { return opened_ ? opened_->folder : QString(); }
    QString lastFile() const { return lastFile_; }
    PhotoModel* photos() { return &photos_; }
    CameraDeck* cameraDeck() const { return deck_.get(); }
    SessionListModel* sessions() { return &sessions_; }
    QVariantList mosaic() const { return mosaic_; }
    QVariantList mosaicWall() const { return mosaicWall_; }
    TaildropController* taildrop() const { return taildrop_.get(); }
    DealController* deal() const { return deal_.get(); }
    ClientModeController* client() const { return client_.get(); }
    MosaicSettings* mosaicLook() const { return mosaicLook_.get(); }
    StationController* station() const { return station_.get(); }

    QString studioTitle() const;
    void setStudioTitle(const QString& title);
    QString sessionsRoot() const;
    /// Carpeta donde se guardan las imágenes de marca de los perfiles importados.
    static QString brandsDir();
    /// La carpeta de sesiones si no se ha elegido otra; depende del canal (Channel.h).
    static QString defaultSessionsRoot();
    void setSessionsRoot(const QString& root);
    /// Carpetas de versiones anteriores cuyas sesiones también se listan.
    void setOlderSessionRoots(const QStringList& roots);
    bool reduceMotion() const;
    void setReduceMotion(bool reduce);
    QVariantList profiles() const;
    QString activeProfileId() const { return profiles_->activeId(); }
    QVariantMap profile() const;
    QColor accentColor() const;
    bool rotateMosaic() const;
    void setRotateMosaic(bool on);
    Q_INVOKABLE QString newProfile(const QString& name);
    /// Guarda el perfil activo como .tetherprofile (sin el PIN ni rutas).
    Q_INVOKABLE bool exportProfile(const QString& fileOrUrl);
    /// Importa un .tetherprofile como perfil nuevo y lo activa.
    Q_INVOKABLE bool importProfile(const QString& fileOrUrl);
    Q_INVOKABLE void deleteProfile(const QString& id);
    /// Vacío = «Sin perfil».
    Q_INVOKABLE void selectProfile(const QString& id);
    /// Cambia un campo del perfil activo (nombres del Anexo 2). false si no vale.
    Q_INVOKABLE bool setProfileValue(const QString& key, const QVariant& value);
    /// [{name, color}] de los acentos permitidos.
    Q_INVOKABLE QVariantList accentPalette() const;
    int cornerRadius() const;
    void setCornerRadius(int radius);
    bool autoConnect() const;
    void setAutoConnect(bool on);
    bool followLatest() const;
    void setFollowLatest(bool follow);
    bool showAllProfiles() const;
    void setShowAllProfiles(bool on);
    /// Pruebas: borrar de verdad en vez de mandar a la papelera del usuario.
    void setUseTrash(bool useTrash);
    QString displayFont() const { return displayFont_; }
    QString uiFont() const { return uiFont_; }

    /// Arranca la cámara con la fuente guardada.
    Q_INVOKABLE void startCamera();
    /// Arranque de la app: conecta solo si «Conectar automáticamente» está activo
    /// y la última vez no se cerró a mitad de una conexión (CAP-82).
    void autoStart();
    /// «Buscar otra vez» (CAP-05).
    Q_INVOKABLE void rescanNetwork();
    /// «Conectar por IP». false si la IP no es válida o la cámara no cabe.
    Q_INVOKABLE bool connectIp(const QString& ip);

    // Guía de USB en Windows (W3). TETHERSTUDIO_FORCE_USB_DRIVER=1/0 fuerza el
    // estado en pruebas y capturas.
    bool needsUsbDriver() const { return needsUsbDriver_; }
    /// Vuelve a mirar los aparatos USB (al buscar otra vez o conectar por USB).
    Q_INVOKABLE void refreshUsbDriver();
    /// zadig.exe junto al ejecutable de la app (ruta absoluta).
    QString zadigPath() const;
    bool zadigAvailable() const;
    /// Abre Zadig (Windows pide permiso de administrador). false si no está.
    Q_INVOKABLE bool openZadig();

    // Preferencias de la interfaz (tamaño de miniaturas, ancho del panel, visor,
    // opciones de exportar…). Se guardan al momento.
    Q_INVOKABLE QVariant pref(const QString& key, const QVariant& fallback) const;
    Q_INVOKABLE void setPref(const QString& key, const QVariant& value);
    /// URL de archivo válida para los diálogos (espacios, «#», «%», Windows…).
    Q_INVOKABLE QUrl fileUrl(const QString& dir, const QString& name = {}) const;
    /// `deal`: paquete, tipo, anticipo y maquillaje (ver DealController::apply); vacío = sin
    /// paquete.
    Q_INVOKABLE bool newSession(const QString& name, const QVariantMap& deal = {});
    Q_INVOKABLE bool openSession(const QString& folder);
    Q_INVOKABLE void closeSession();
    /// «X» (CAP-17): guarda, cierra la sesión y suelta la cámara. Si no se puede
    /// guardar, avisa con endSessionFailed; con `discardUnsaved` cierra igual y pierde
    /// las marcas sin guardar (las fotos ya escritas siguen en la carpeta).
    Q_INVOKABLE void endSession(bool discardUnsaved = false);
    /// «Pasar sesión a <puesto>»: guarda y avisa al vecino `host`; si contesta, termina
    /// la sesión aquí (y suelta la cámara) para que siga allí. Si no, sigue abierta y avisa.
    Q_INVOKABLE void handOffSession(const QString& host);
    /// Papelera de la cabecera (CAP-17): manda la carpeta de la sesión abierta a
    /// la papelera del sistema. true si se pudo.
    Q_INVOKABLE bool trashSession();
    /// CAP-61: mueve el archivo a la papelera y lo quita de la sesión con su
    /// elegida y sus estrellas. Si no se puede mover, avisa y no cambia nada.
    Q_INVOKABLE bool deletePhoto(const QString& file);
    Q_INVOKABLE void capture();
    Q_INVOKABLE void refreshSessions();
    Q_INVOKABLE void togglePinned(const QString& folder);
    /// Asigna un perfil existente a una sesión que no tiene (las de versiones
    /// anteriores). Nada con el candado del modo cliente puesto.
    Q_INVOKABLE bool assignProfile(const QString& folder, const QString& profileId);

    /// what: 0 elegidas, 1 valoradas, 2 elegidas y valoradas.
    /// files: 0 JPG, 1 ARW, 2 ambos. format: 0 líneas, 1 comas.
    /// files: 0 JPG, 1 ARW, 2 ambos, 3 sin extensión.
    Q_INVOKABLE QString exportText(int what, int files, int format) const;
    /// «Guardar .txt…» (CAP-72): UTF-8, atómico. Recuerda la carpeta.
    Q_INVOKABLE bool saveText(const QString& fileOrUrl, const QString& text);
    /// Carpeta que se propone para «Guardar .txt…»: la última usada o la de la sesión.
    Q_INVOKABLE QString exportFolder() const;
    /// Ctrl+E (CAP-75): copia la foto a `fileOrUrl`. Nunca sobre sí misma; si la
    /// copia falla, el archivo que ya existía en el destino queda intacto.
    Q_INVOKABLE bool exportPhoto(const QString& file, const QString& fileOrUrl);
    /// Elimina varias fotos (CAP-34). Devuelve las que no se pudieron mover.
    Q_INVOKABLE QStringList deletePhotos(const QStringList& files);
    Q_INVOKABLE void revealPhoto(const QString& file);
    Q_INVOKABLE void copyText(const QString& text);
    Q_INVOKABLE void emailText(const QString& text);
    Q_INVOKABLE void revealSession();
    /// Muestra un archivo en el Finder (su carpeta).
    Q_INVOKABLE void revealFile(const QString& path);
    /// Lee EXIF en segundo plano y responde con exifReady.
    Q_INVOKABLE void requestExif(const QString& path);
    /// Pasa a la sesión abierta las fotos de «Sin sesión». Devuelve cuántas.
    Q_INVOKABLE int importInbox();
    /// Escribe un informe de diagnóstico (versiones, ajustes, registro) en
    /// `folder` (por defecto, el Escritorio) y devuelve su ruta, o vacío si falla.
    Q_INVOKABLE QString exportDiagnostics(const QString& folder = {});

    int pendingPhotos() const { return pendingPhotos_; }
    QString pendingReason() const { return pendingPhotos_ > 0 ? diskMessage_ : QString(); }
    bool pendingRecovered() const { return recoveredTimer_.isActive(); }
    /// Lo que dura en pantalla «hay espacio otra vez».
    static constexpr int kRecoveredNoticeMs = 6000;
    int inboxCount() const { return inboxCount_; }
    QString missingNotice() const { return missingNotice_; }
    QString deviceNotice() const { return deviceNotice_; }
    /// Lo que dura en pantalla el aviso de cambios de un móvil.
    static constexpr int kDeviceNoticeMs = 6000;
    /// «Entendido»: quita el aviso; en la sesión sigue anotado.
    Q_INVOKABLE void dismissMissing();

    /// Guarda ya lo pendiente (al cerrar la app o la sesión). false si falló:
    /// el cambio sigue pendiente y se reintenta.
    bool flush();

    /// Carpeta donde caen las fotos que llegan sin sesión abierta.
    QString inboxDir() const;

signals:
    void cameraChanged();
    void usbDriverChanged();
    void messageChanged();
    void sessionChanged();
    void sessionsChanged();
    void settingsChanged();
    void photoArrived(int number);
    /// La primera foto de una sesión recién iniciada: la interfaz la abre en grande.
    void firstPhotoArrived(int row);
    void lastFileChanged();
    void exifReady(const QString& path, const QVariantMap& info);
    void pendingChanged();
    void missingChanged();
    void deviceNoticeChanged();
    void networkCamerasChanged();
    void homeMessageChanged();
    void inboxChanged();
    /// No se pudo guardar al terminar la sesión: la interfaz pregunta si cerrar igual.
    void endSessionFailed(const QString& reason);

private:
    friend class ::TstAppSession;  // prueba la llegada de fotos sin depender de tiempos

    void attachCamera(const QString& source);
    /// Suelta la cámara en uso sin bloquear; sus fotos en camino se siguen guardando.
    void releasePrimary();
    bool hasCamera() const { return !primary_.isEmpty() || hub_->isReleasing(); }
    void wireHub();
    /// La cámara que resume el estado en pantalla: la principal o, si no está, otra conectada.
    QString statusSource() const;
    /// Quita el aviso de conexión de esa cámara si todavía está en pantalla.
    void clearCameraNotice(const QString& source);
    void createDeck();
    /// Una cámara guardada cambió de IP (o quedó buscándose): se sigue con ella.
    void onCameraMoved(const QString& from, const QString& to);
    /// La hace principal y la conecta (desde «+ Cámara» o la automática).
    void connectPrimary(const QString& source);
    /// `source`: la cámara que la sacó; su nombre se anota en la foto.
    void onPhotoSaved(const QString& source, const QString& path, const QDateTime& capturedAt);
    /// Foto que otro puesto sacó en la sesión abierta: se añade sin recargar la galería.
    void onPhotoCopied(const QString& path, const QDateTime& arrivedAt, const QString& camera);
    void onHandedOff(const QString& sessionId, const QString& error);
    /// Elegidas y estrellas de otro puesto o de un móvil (`device` con id) en la sesión
    /// abierta; las de un móvil se avisan con `deviceNotice`.
    Status mergeOpenMarks(const QJsonObject& registers, const PeerDevice& device = {});
    void setDeviceNotice(const QString& notice);
    void setMessage(const QString& message, const QString& hint);
    /// `nombre-N.ext` de otra cámara que `nombre.ext`: avisa una vez por sesión.
    void warnNameClash(const QString& file, const QString& camera);
    /// Salto en la numeración desde la foto anterior de esa cámara: se anota y se avisa.
    void checkMissing(const QString& file, const QString& camera);
    void setLastFile(const QString& file);
    void updateDestination();
    /// Prueba la carpeta de sesiones y avisa si está bloqueada. true si se puede escribir.
    bool checkSessionsRoot();
    bool samePhotosDir(const QString& dir) const;
    void scheduleSave();
    void openOpened(OpenedSession opened);
    void countInbox();
    QString localPath(const QString& fileOrUrl) const;
    QString findInSession(const QByteArray& data) const;
    QSettings& settings();

    BackendFactory factory_;
    std::unique_ptr<StudioProfiles> profiles_;
    void applyAppIcon();
    NetworkDiscovery discovery_;
    std::unique_ptr<QSettings> ownSettings_;
    QSettings* settings_ = nullptr;
    std::unique_ptr<TaildropController> taildrop_;
    std::unique_ptr<DealController> deal_;
    void configureStore();
    std::unique_ptr<ClientModeController> client_;
    std::unique_ptr<MosaicSettings> mosaicLook_;
    std::unique_ptr<StationController> station_;
    /// Todas las cámaras de este equipo. Por ahora la app usa una: `primary_`.
    std::unique_ptr<CameraHub> hub_;
    std::unique_ptr<CameraDeck> deck_;
    /// Sigue a las cámaras Wi-Fi por su MAC cuando cambian de IP (después de deck_).
    std::unique_ptr<WifiCameraTracker> tracker_;
    /// La principal es una cámara Wi-Fi cuya IP aún no se sabe: se conecta al verla.
    bool waitingForCamera_ = false;
    bool needsUsbDriver_ = false;  ///< Sony por USB sin WinUSB (solo Windows)
    /// La principal se soltó con «Soltar»: abrir una sesión no la vuelve a tomar.
    bool releasedByUser_ = false;
    QString primary_;                  ///< origen de la cámara en uso; vacío = ninguna
    bool restartPending_ = false;      ///< arrancar la nueva cuando la vieja quede libre
    bool dirty_ = false;               ///< hay cambios sin guardar
    int saveFailures_ = 0;             ///< fallos seguidos al guardar la sesión abierta
    bool saveBlockedWarned_ = false;   ///< ya se avisó en esta sesión de que no se guarda
    QString pendingHandoff_;           ///< sesión cuyo traspaso espera respuesta
    QString saveError_;                ///< último error al guardar
    bool nameClashWarned_ = false;     ///< ya se avisó en esta sesión de nombres repetidos
    bool awaitingFirstPhoto_ = false;  ///< sesión nueva que aún no tiene fotos
    bool rootWritable_ = true;         ///< la carpeta de sesiones acepta escrituras
    int pendingPhotos_ = 0;
    int inboxCount_ = 0;
    int refreshGeneration_ = 0;
    QString diskMessage_;
    QString missingNotice_;  ///< aviso de fotos que quedaron en la tarjeta
    QTimer recoveredTimer_;  ///< activo mientras se muestra «hay espacio otra vez»
    QString deviceNotice_;
    QTimer deviceNoticeTimer_;  ///< quita el aviso de cambios de un móvil
    /// Con el modo demostración y sin sesión, las fotos de prueba van aquí y se
    /// borran solas: nunca a la carpeta real del usuario.
    QTemporaryDir demoScratch_;
    bool useTrash_ = true;  ///< aviso mostrado cuando empezaron a esperar fotos  ///< descarta
                            ///< listados viejos que lleguen tarde
    std::unique_ptr<SessionStore> store_;
    QStringList olderSessionRoots_;
    std::optional<OpenedSession> opened_;
    PhotoModel photos_;
    SessionListModel sessions_;
    /// Todas las sesiones, también las de otros perfiles: el diagnóstico esconde
    /// sus nombres aunque Inicio no las muestre.
    QVector<SessionSummary> allSessions_;
    QTimer saveTimer_;
    QHash<QString, QString> cameraLabels_;   ///< nombre en pantalla de cada cámara conectada
    QHash<QString, QString> cameraNotices_;  ///< aviso de conexión vigente de cada cámara
    QString message_;
    QString hint_;
    QString lastFile_;
    QVariantList mosaic_;
    QVariantList mosaicWall_;
    QString displayFont_;
    QString uiFont_;
    /// Lecturas de la lista de sesiones en segundo plano. Antes de borrar una sesión
    /// se espera a que terminen: Windows no borra un session.json que otro hilo lee.
    /// Va al final para destruirse primero: espera a las lecturas en curso.
    QThreadPool sessionReaders_;
};

}  // namespace tetherstudio
