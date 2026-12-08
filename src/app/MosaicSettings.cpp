#include "app/MosaicSettings.h"

#include <QStringList>
#include <algorithm>
#include <array>

namespace tetherstudio {

namespace {

const QString kKeyMotion = QStringLiteral("ui/mosaicMotion");
const QString kKeyStyle = QStringLiteral("ui/mosaicStyle");
const QString kKeyGap = QStringLiteral("ui/mosaicGap");
const QString kKeyMargin = QStringLiteral("ui/mosaicMargin");
const QString kKeyRounding = QStringLiteral("ui/mosaicRounding");
const QStringList kStyles{QStringLiteral("mixed"), QStringLiteral("zoom"), QStringLiteral("pan"),
                          QStringLiteral("slide"), QStringLiteral("flip")};

struct Preset {
    const char* id;
    int gap, margin, rounding;
};
// «classic» es el aspecto de fábrica.
constexpr std::array<Preset, 4> kPresets{
    {{"joined", 0, 0, 0}, {"classic", 8, 32, 4}, {"open", 24, 48, 12}, {"round", 16, 32, 100}}};
constexpr const Preset& kDefault = kPresets[1];

}  // namespace

MosaicSettings::MosaicSettings(QSettings* settings, QObject* parent)
    : QObject(parent), settings_(settings) {}

bool MosaicSettings::motion() const { return settings_->value(kKeyMotion, true).toBool(); }

void MosaicSettings::setMotion(bool on) {
    if (on == motion()) return;
    settings_->setValue(kKeyMotion, on);
    emit changed();
}

QString MosaicSettings::style() const {
    const QString saved = settings_->value(kKeyStyle).toString();
    return kStyles.contains(saved) ? saved : kStyles.first();
}

void MosaicSettings::setStyle(const QString& style) {
    if (!kStyles.contains(style) || style == this->style()) return;
    settings_->setValue(kKeyStyle, style);
    emit changed();
}

int MosaicSettings::number(const QString& key, int fallback, int max) const {
    bool ok = false;
    const int saved = settings_->value(key, fallback).toInt(&ok);
    return ok ? std::clamp(saved, 0, max) : fallback;
}

void MosaicSettings::setNumber(const QString& key, int value, int current, int max) {
    const int clamped = std::clamp(value, 0, max);
    if (clamped == current) return;
    settings_->setValue(key, clamped);
    emit changed();
}

int MosaicSettings::gap() const { return number(kKeyGap, kDefault.gap, kMaxGap); }
void MosaicSettings::setGap(int pixels) { setNumber(kKeyGap, pixels, gap(), kMaxGap); }

int MosaicSettings::margin() const { return number(kKeyMargin, kDefault.margin, kMaxMargin); }
void MosaicSettings::setMargin(int pixels) { setNumber(kKeyMargin, pixels, margin(), kMaxMargin); }

int MosaicSettings::rounding() const {
    return number(kKeyRounding, kDefault.rounding, kMaxRounding);
}
void MosaicSettings::setRounding(int percent) {
    setNumber(kKeyRounding, percent, rounding(), kMaxRounding);
}

QString MosaicSettings::preset() const {
    for (const Preset& p : kPresets)
        if (p.gap == gap() && p.margin == margin() && p.rounding == rounding())
            return QString::fromLatin1(p.id);
    return {};
}

void MosaicSettings::applyPreset(const QString& id) {
    for (const Preset& p : kPresets) {
        if (id != QLatin1String(p.id)) continue;
        setGap(p.gap);
        setMargin(p.margin);
        setRounding(p.rounding);
        return;
    }
}

}  // namespace tetherstudio
