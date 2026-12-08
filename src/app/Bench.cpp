#include "app/Bench.h"

#include <QtGlobal>
#if defined(Q_OS_UNIX)
#include <sys/resource.h>
#include <unistd.h>
#endif
#if defined(Q_OS_MACOS)
#include <mach/mach.h>
#endif
#if defined(Q_OS_WIN)
#include <windows.h>
// psapi.h necesita windows.h antes.
#include <psapi.h>
#endif

#include <QBuffer>
#include <QCoreApplication>
#include <QFile>
#include <QImage>
#include <QPainter>
#include <QQuickWindow>
#include <QTextStream>
#include <QTimer>
#include <algorithm>

#include "core/session/SessionStore.h"
#include "core/util/AtomicFile.h"

namespace tetherstudio {

namespace {

constexpr int kVariants = 24;  // fotos distintas; el resto son copias con otro nombre

QByteArray makePhoto(int seed) {
    // Del tamaño de la copia «2M» de la a7C (F0): 1616×1080.
    QImage img(1616, 1080, QImage::Format_RGB32);
    QPainter p(&img);
    QLinearGradient g(0, 0, 1616, 1080);
    g.setColorAt(0, QColor::fromHsv((seed * 37) % 360, 90, 120));
    g.setColorAt(1, QColor::fromHsv((seed * 37 + 120) % 360, 140, 40));
    p.fillRect(img.rect(), g);
    p.setRenderHint(QPainter::Antialiasing);
    for (int i = 0; i < 12; ++i) {
        p.setBrush(QColor::fromHsv((seed * 53 + i * 29) % 360, 120, 200, 90));
        p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF((seed * 97 + i * 131) % 1616, (seed * 61 + i * 89) % 1080),
                      60 + i * 14, 40 + i * 9);
    }
    p.end();
    QByteArray out;
    QBuffer b(&out);
    b.open(QIODevice::WriteOnly);
    img.save(&b, "JPG", 85);
    return out;
}

double residentMegabytes() {
#if defined(Q_OS_MACOS)
    mach_task_basic_info info{};
    mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
    if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, reinterpret_cast<task_info_t>(&info),
                  &count) != KERN_SUCCESS)
        return -1;
    return double(info.resident_size) / (1024.0 * 1024.0);
#elif defined(Q_OS_LINUX)
    QFile statm(QStringLiteral("/proc/self/statm"));
    if (!statm.open(QIODevice::ReadOnly)) return -1;
    const QList<QByteArray> parts = statm.readAll().split(' ');
    return parts.size() > 1
               ? parts.at(1).toDouble() * double(sysconf(_SC_PAGESIZE)) / (1024.0 * 1024.0)
               : -1;
#elif defined(Q_OS_WIN)
    PROCESS_MEMORY_COUNTERS counters{};
    if (!GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters))) return -1;
    return double(counters.WorkingSetSize) / (1024.0 * 1024.0);
#else
    return -1;
#endif
}

double peakMegabytes() {
#if defined(Q_OS_UNIX)
    rusage usage{};
    getrusage(RUSAGE_SELF, &usage);
#if defined(Q_OS_MACOS)
    return double(usage.ru_maxrss) / (1024.0 * 1024.0);  // bytes en macOS
#else
    return double(usage.ru_maxrss) / 1024.0;  // KB en Linux
#endif
#elif defined(Q_OS_WIN)
    PROCESS_MEMORY_COUNTERS counters{};
    if (!GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters))) return -1;
    return double(counters.PeakWorkingSetSize) / (1024.0 * 1024.0);
#else
    return -1;
#endif
}

QTextStream& out() {
    static QTextStream s(stdout);
    return s;
}

}  // namespace

Bench::Bench(int photos, QString root) : photos_(std::max(1, photos)), root_(std::move(root)) {}

bool Bench::prepare() {
    SessionStore store(root_);
    auto opened =
        store.create(QStringLiteral("Prueba de rendimiento"), QDateTime::currentDateTime());
    if (!opened) {
        out() << "bench: " << opened.error() << Qt::endl;
        return false;
    }
    QVector<QByteArray> variants;
    for (int i = 0; i < kVariants; ++i) variants << makePhoto(i);
    const QDateTime start = QDateTime::currentDateTimeUtc().addSecs(-photos_ * 5);
    for (int i = 0; i < photos_; ++i) {
        const QString name = QStringLiteral("DSC%1.JPG").arg(10000 + i, 5, 10, QLatin1Char('0'));
        auto saved = AtomicFile::writeNew(opened->photosDir(), name, variants.at(i % kVariants));
        if (!saved) {
            out() << "bench: " << saved.error() << Qt::endl;
            return false;
        }
        opened->session.addPhoto(name, start.addSecs(i * 5));
    }
    if (auto saved = store.save(*opened); !saved) {
        out() << "bench: " << saved.error() << Qt::endl;
        return false;
    }
    sessionFolder_ = opened->folder;
    out() << "bench: " << photos_ << " fotos en " << sessionFolder_
          << " · tras preparar: " << QString::number(residentMegabytes(), 'f', 0) << " MB, pico "
          << QString::number(peakMegabytes(), 'f', 0) << " MB" << Qt::endl;
    return true;
}

void Bench::attach(QQuickWindow* window) {
    frameNs_.reserve(2000);
    clock_.start();
    connect(window, &QQuickWindow::frameSwapped, this, [this] {
        const qint64 now = clock_.nsecsElapsed();
        if (now >= qint64(kWarmupMs) * 1000000 && last_ >= 0) frameNs_.push_back(now - last_);
        last_ = now;
    });
    if (qEnvironmentVariableIsSet("TETHERSTUDIO_BENCH_TRACE")) {
        auto* trace = new QTimer(this);
        connect(trace, &QTimer::timeout, this, [this] {
            out() << "bench: t=" << clock_.elapsed() << " ms rss "
                  << QString::number(residentMegabytes(), 'f', 0) << " pico "
                  << QString::number(peakMegabytes(), 'f', 0) << Qt::endl;
        });
        trace->start(100);
    }
    QTimer::singleShot(kWarmupMs, this, [] {
        out() << "bench: al empezar a medir: " << QString::number(residentMegabytes(), 'f', 0)
              << " MB, pico " << QString::number(peakMegabytes(), 'f', 0) << " MB" << Qt::endl;
    });
    QTimer::singleShot(kWarmupMs + kMeasureMs, this, &Bench::report);
}

void Bench::report() {
    QVector<qint64> sorted = frameNs_;
    std::sort(sorted.begin(), sorted.end());
    const auto pct = [&sorted](double q) {
        if (sorted.isEmpty()) return 0.0;
        return double(sorted.at(qsizetype(q * double(sorted.size() - 1)))) / 1e6;
    };
    const double fps = double(frameNs_.size()) / (kMeasureMs / 1000.0);
    const auto slow = std::count_if(frameNs_.begin(), frameNs_.end(),
                                    [](qint64 ns) { return ns > 25 * 1000000LL; });
    const double rss = residentMegabytes();
    const double peak = peakMegabytes();
    // Fluidez a 60 Hz: el 95 % de los fotogramas en ≤ 20 ms y menos del 1 % por
    // encima de 25 ms. Los fps medios se informan, pero no deciden: macOS deja de
    // pedir fotogramas si la ventana queda tapada, y eso no es un tirón de la app.
    const bool smooth = !frameNs_.isEmpty() && pct(0.95) <= kMaxP95Ms &&
                        double(slow) < 0.01 * double(frameNs_.size());
    const bool ok = smooth && peak < kMaxMegabytes;
    out() << "bench: fotogramas " << frameNs_.size() << " en " << kMeasureMs / 1000 << " s\n"
          << "bench: fps " << QString::number(fps, 'f', 1) << " · p50 "
          << QString::number(pct(0.5), 'f', 1) << " ms · p95 " << QString::number(pct(0.95), 'f', 1)
          << " ms · p99 " << QString::number(pct(0.99), 'f', 1) << " ms · >25 ms: " << slow << "\n"
          << "bench: memoria " << QString::number(rss, 'f', 0) << " MB · pico "
          << QString::number(peak, 'f', 0) << " MB\n"
          << "bench: puerta F2 " << (ok ? "SUPERADA" : "NO superada") << Qt::endl;
    QCoreApplication::exit(ok ? 0 : 4);
}

}  // namespace tetherstudio
