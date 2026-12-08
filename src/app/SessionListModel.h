#pragma once

#include <QAbstractListModel>
#include <QSet>
#include <QVector>

#include "core/session/SessionStore.h"

namespace tetherstudio {

/// Sesiones anteriores para la pantalla de inicio: fijadas primero y luego de
/// la más nueva a la más vieja.
class SessionListModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    enum Role {
        FolderRole = Qt::UserRole + 1,
        NameRole,
        DateRole,  ///< «27 nov 2026»
        PhotoCountRole,
        PickedCountRole,
        CoverRole,  ///< URL del proveedor o vacía
        ErrorRole,
        PinnedRole,
        PicksRole,    ///< URLs de las elegidas (la tarjeta cambia de foto cada 3 s)
        TypeRole,     ///< tipo de sesión del paquete
        ProfileRole,  ///< perfil con que se creó; vacío en las de versiones anteriores
    };
    Q_ENUM(Role)

    explicit SessionListModel(QObject* parent = nullptr);

    void setSessions(QVector<SessionSummary> sessions, QSet<QString> pinned);
    const QVector<SessionSummary>& sessions() const { return sessions_; }
    const QSet<QString>& pinned() const { return pinned_; }
    /// Fija o suelta; devuelve el nuevo estado.
    bool togglePinned(const QString& folder);

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

signals:
    void countChanged();

private:
    void sortSessions();

    QVector<SessionSummary> sessions_;
    QSet<QString> pinned_;
};

}  // namespace tetherstudio
