#pragma once

#include <QIcon>
#include <QImage>
#include <QQuickImageProvider>

namespace tetherstudio::AppIcons {

constexpr int kCount = 10;

/// Dibuja el icono `variant` (1–10) a `size` px. Dibujados con QPainter: sin
/// imágenes de fuera ni marcas de terceros.
QImage draw(int variant, int size);
QIcon icon(int variant);

/// «image://appicon/N» para las vistas previas de Ajustes.
class Provider : public QQuickImageProvider {
public:
    Provider() : QQuickImageProvider(QQuickImageProvider::Image) {}
    QImage requestImage(const QString& id, QSize* size, const QSize& requestedSize) override;
};

}  // namespace tetherstudio::AppIcons
