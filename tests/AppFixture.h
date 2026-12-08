#pragma once

#include <QSettings>
#include <QtTest>
#include <memory>

#include "app/AppController.h"
#include "app/CameraDeck.h"
#include "core/camera/MockBackend.h"

using namespace tetherstudio;  // las pruebas escriben sin prefijo

// Montaje común de las pruebas del controlador: ajustes en una carpeta temporal,
// con la cámara de prueba, y ayudas para fingir cámaras.
struct AppFixture {
    QTemporaryDir dir_;
    std::unique_ptr<QSettings> settings_;

    void resetSettings() {
        settings_ = std::make_unique<QSettings>(dir_.filePath("s.ini"), QSettings::IniFormat);
        settings_->clear();
        // Una carpeta de sesiones por prueba: ninguna ve las sesiones de otra.
        settings_->setValue("sessions/root", dir_.filePath(QTest::currentTestFunction()));
        settings_->setValue("camera/source", "mock");
    }

    static AppController::BackendFactory scripted(int photos) {
        return [photos](const QString&) {
            auto mock = std::make_unique<MockBackend>();
            QVector<MockBackend::Step> steps;
            for (int i = 1; i <= photos; ++i)
                steps << MockBackend::Step::photo(QStringLiteral("DSC%1.JPG").arg(i));
            mock->script(steps);
            return mock;
        };
    }

    static QVariantMap cameraIn(const QVariantList& list, const QString& source) {
        for (const QVariant& v : list)
            if (v.toMap().value("source").toString() == source) return v.toMap();
        return {};
    }

    /// Cámaras que nunca contestan: la conexión se queda reintentando.
    static AppController::BackendFactory unreachable() {
        return [](const QString&) {
            auto mock = std::make_unique<MockBackend>();
            mock->failOpenWith(CameraError::Kind::NoCamera);
            return mock;
        };
    }

    /// Hace aparecer una cámara en la red, como si se anunciara por SSDP.
    static void announce(AppController& app, const QString& ip, const QString& name,
                         const QDateTime& when = QDateTime::currentDateTimeUtc()) {
        app.networkDiscovery()->ingest(ip, {"UPnP/1.0 ImagingDevice/1.0", {}, {}, {}}, when);
        app.networkDiscovery()->describe(ip, {name, "Sony", name, {}});
    }
};
