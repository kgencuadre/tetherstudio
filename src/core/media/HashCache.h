#pragma once

#include <QFuture>
#include <QString>
#include <memory>

namespace tetherstudio {

/// SHA-256 en hexadecimal (minúsculas) leyendo el archivo entero; vacío si no se
/// puede leer. Bloquea: llamar fuera del hilo de la interfaz.
QString sha256OfFile(const QString& path);

/// SHA-256 de archivos, recordado por (ruta, tamaño, fecha de modificación): si
/// cambia el tamaño o la fecha, se vuelve a calcular. Las copias comparten la
/// misma caché, así que se puede pasar por valor a otro hilo. Segura entre hilos.
class HashCache {
public:
    HashCache();

    /// Bloquea mientras lee el archivo: llamar fuera del hilo de la interfaz.
    /// Vacío si el archivo no existe o no se puede leer.
    QString sha256(const QString& path) const;

    /// Lo mismo, calculado en el grupo de hilos global.
    QFuture<QString> sha256Async(const QString& path) const;

private:
    struct State;
    std::shared_ptr<State> state_;
};

}  // namespace tetherstudio
