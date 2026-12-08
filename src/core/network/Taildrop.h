#pragma once

#include <QObject>
#include <QPointer>
#include <QString>
#include <QVector>
#include <memory>

class QDateTime;
class QProcess;
class QTemporaryDir;

namespace tetherstudio {

/// Envía la lista de una selección como .txt a otro equipo de la red Tailscale
/// del estudio (Taildrop, CAP-73), con la herramienta de línea de comandos de
/// Tailscale: «tailscale status --json» para los equipos y «tailscale file cp» para
/// enviar. Con la app de Tailscale para macOS el texto va por la entrada estándar
/// («--name=<archivo> -»), porque su sandbox no puede leer archivos del disco; en
/// los demás (Windows, Linux, la herramienta suelta) va un .txt temporal de
/// verdad: en Windows la entrada estándar se quedaba «enviando» para siempre.
/// Todo es asíncrono: nunca bloquea la interfaz y cada orden tiene un tiempo máximo.
class Taildrop : public QObject {
    Q_OBJECT
public:
    struct Device {
        QString name;   ///< nombre corto de MagicDNS, el que usa «file cp»
        QString label;  ///< nombre que se muestra
        QString os;
        bool online = false;
    };
    enum class Result { Sent, Offline, NotInstalled, Failed };
    Q_ENUM(Result)
    /// Cómo recibe la herramienta el texto.
    enum class Input { Stdin, File };

    /// `cli` vacío: la busca (TETHERSTUDIO_TAILSCALE, PATH y la app de macOS).
    explicit Taildrop(QString cli = {}, QObject* parent = nullptr);
    ~Taildrop() override;

    static QString locateCli();
    /// Equipos de «status --json» sin el propio: conectados primero, Mac antes
    /// que el resto y por nombre. Los de nombre inválido se descartan.
    static QVector<Device> parseStatus(const QByteArray& json);
    /// true si Tailscale está apagado o sin sesión en este equipo.
    static bool isStopped(const QByteArray& json);
    /// Solo letras, números, punto y guion; sin guion ni punto al principio.
    static bool isValidDevice(const QString& name);

    /// Texto de error de devicesListed cuando falta la herramienta.
    static QString notInstalledMessage();
    /// true para el programa de la app de macOS (sandbox: sin acceso a archivos).
    static bool needsStdin(const QString& cli);
    /// «Boda» → «Boda 2026-12-04 18-05-09»: cada envío con su nombre, sin choques.
    static QString stampedName(const QString& base, const QDateTime& at);

    Input input() const { return input_; }
    void setInput(Input input) { input_ = input; }

    bool busy() const { return !sender_.isNull(); }

    void listDevices();
    /// Envía `text` como un .txt llamado `fileName` a `device`.
    void send(const QString& text, const QString& fileName, const QString& device);

signals:
    /// `error` vacío si la lista se pudo leer.
    void devicesListed(const QVector<tetherstudio::Taildrop::Device>& devices,
                       const QString& error);
    /// `detail`: la primera línea del error de la herramienta, si la hay.
    void finished(tetherstudio::Taildrop::Result result, const QString& detail);

private:
    /// Prepara la orden (sin arrancarla) con su límite de tiempo.
    QProcess* run(const QStringList& args, int timeoutMs);
    /// Arranca la orden: siempre después de conectar sus señales.
    static void start(QProcess* proc);
    void finishSend(Result result, const QString& detail);

    QString cli_;
    Input input_ = Input::File;
    std::unique_ptr<QTemporaryDir> sendDir_;  ///< el .txt del envío en curso
    QPointer<QProcess> lister_;
    QPointer<QProcess> sender_;
};

}  // namespace tetherstudio

Q_DECLARE_METATYPE(tetherstudio::Taildrop::Device)
