#include "app/TaildropController.h"

#include <QDateTime>

namespace tetherstudio {

namespace {
const QString kKeyDevice = QStringLiteral("export/taildropDevice");
}

TaildropController::TaildropController(QSettings* settings, QObject* parent)
    : QObject(parent), settings_(settings) {}

Taildrop& TaildropController::drop() {
    if (drop_) return *drop_;
    drop_ = std::make_unique<Taildrop>();
    connect(drop_.get(), &Taildrop::devicesListed, this,
            [this](const QVector<Taildrop::Device>& list, const QString& error) {
                QVariantList out;
                for (const Taildrop::Device& d : list)
                    out << QVariantMap{{QStringLiteral("name"), d.name},
                                       {QStringLiteral("label"), d.label},
                                       {QStringLiteral("os"), d.os},
                                       {QStringLiteral("online"), d.online}};
                devices_ = out;
                if (error.isEmpty())
                    setState({});
                else if (error == Taildrop::notInstalledMessage())
                    setState(QStringLiteral("missing"));
                else
                    setState(QStringLiteral("error"), error);
            });
    connect(drop_.get(), &Taildrop::finished, this,
            [this](Taildrop::Result result, const QString& detail) {
                switch (result) {
                    case Taildrop::Result::Sent: return setState(QStringLiteral("sent"));
                    case Taildrop::Result::Offline:
                        return setState(QStringLiteral("offline"), detail);
                    case Taildrop::Result::NotInstalled: return setState(QStringLiteral("missing"));
                    case Taildrop::Result::Failed: return setState(QStringLiteral("error"), detail);
                }
            });
    return *drop_;
}

QString TaildropController::device() const {
    const QString saved = settings_->value(kKeyDevice).toString();
    return Taildrop::isValidDevice(saved) ? saved : QString();  // un ajuste dañado se ignora
}

bool TaildropController::setDevice(const QString& name) {
    if (!Taildrop::isValidDevice(name)) return false;
    if (name != device()) {
        settings_->setValue(kKeyDevice, name);
        emit changed();
    }
    return true;
}

void TaildropController::setState(const QString& state, const QString& detail) {
    state_ = state;
    detail_ = detail;
    emit changed();
}

void TaildropController::listDevices() {
    if (state_ == QStringLiteral("sending")) return;  // el envío manda en el estado
    setState(QStringLiteral("listing"));
    drop().listDevices();
}

void TaildropController::clearResult() {
    if (state_ != QStringLiteral("sending") && state_ != QStringLiteral("listing")) setState({});
}

void TaildropController::send(const QString& text, const QString& fileName) {
    if (state_ == QStringLiteral("sending")) return;
    setState(QStringLiteral("sending"));
    // Con fecha y hora: enviar dos veces la misma sesión no choca con «ya existe».
    drop().send(text, Taildrop::stampedName(fileName, QDateTime::currentDateTime()), device());
}

}  // namespace tetherstudio
