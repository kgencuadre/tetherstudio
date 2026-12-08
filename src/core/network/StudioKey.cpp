#include "core/network/StudioKey.h"

#include <QRandomGenerator>
#include <QSettings>
#include <array>

namespace tetherstudio::StudioKey {

namespace {

const QByteArray kAlphabet = QByteArrayLiteral("ABCDEFGHIJKLMNOPQRSTUVWXYZ234567");
constexpr int kBitsPerChar = 5;
/// Bits de la última letra que no llevan datos (52 × 5 − 256): deben ser cero.
constexpr int kPaddingBits = kChars * kBitsPerChar - kBytes * 8;

QString grouped(const QString& plain) {
    QString out;
    for (int i = 0; i < plain.size(); i += kGroup) {
        if (i > 0) out += QLatin1Char('-');
        out += plain.mid(i, kGroup);
    }
    return out;
}

}  // namespace

QString generate() {
    std::array<quint32, kBytes / 4> words{};
    QRandomGenerator::system()->fillRange(words.data(), words.size());
    const QByteArray bytes(reinterpret_cast<const char*>(words.data()), kBytes);
    QString plain;
    quint32 buffer = 0;
    int bits = 0;
    for (const char byte : bytes) {
        buffer = (buffer << 8) | quint8(byte);
        bits += 8;
        while (bits >= kBitsPerChar) {
            bits -= kBitsPerChar;
            plain += QLatin1Char(kAlphabet.at((buffer >> bits) & 0x1f));
        }
    }
    if (bits > 0) plain += QLatin1Char(kAlphabet.at((buffer << (kBitsPerChar - bits)) & 0x1f));
    return grouped(plain);
}

QString normalize(const QString& text) {
    QString plain;
    for (const QChar c : text) {
        if (c == QLatin1Char('-') || c.isSpace()) continue;
        const QChar upper = c.toUpper();
        if (upper.unicode() > 0x7f || !kAlphabet.contains(char(upper.unicode()))) return {};
        plain += upper;
    }
    if (plain.size() != kChars) return {};
    const auto last = kAlphabet.indexOf(char(plain.back().unicode()));
    if ((last & ((1 << kPaddingBits) - 1)) != 0) return {};
    return plain;
}

bool isValid(const QString& text) { return !normalize(text).isEmpty(); }

bool matches(const QString& a, const QString& b) {
    const QString x = normalize(a);
    const QString y = normalize(b);
    if (x.isEmpty() || y.isEmpty()) return false;
    // Las dos miden kChars: se recorren enteras, sin salir al primer distinto.
    char16_t diff = 0;
    for (int i = 0; i < kChars; ++i) diff |= char16_t(x.at(i).unicode() ^ y.at(i).unicode());
    return diff == 0;
}

QString load(const QSettings& settings) {
    const QString plain = normalize(settings.value(kSettingsKey).toString());
    return plain.isEmpty() ? QString() : grouped(plain);
}

Status save(QSettings& settings, const QString& key) {
    const QString plain = normalize(key);
    if (plain.isEmpty()) return fail(QStringLiteral("La clave del estudio no es válida"));
    settings.setValue(kSettingsKey, grouped(plain));
    settings.sync();
    if (settings.status() != QSettings::NoError)
        return fail(QStringLiteral("No se pudo guardar la clave del estudio"));
    return {};
}

}  // namespace tetherstudio::StudioKey
