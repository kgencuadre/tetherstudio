#include "core/session/SessionName.h"

#include <QRegularExpression>
#include <QStringList>

namespace tetherstudio::SessionName {

namespace {

const QString kFallback = QStringLiteral("Sesión");

bool isWindowsReserved(const QString& name) {
    static const QStringList reserved = {
        "CON",  "PRN",  "AUX",  "NUL",  "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7",
        "COM8", "COM9", "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9"};
    return reserved.contains(name.toUpper());
}

}  // namespace

QString sanitize(const QString& input) {
    QString out;
    out.reserve(input.size());
    for (const QChar c : input) {
        if (c.category() == QChar::Other_Control || c == QChar::LineSeparator ||
            c == QChar::ParagraphSeparator) {
            out += QLatin1Char(' ');
        } else if (QStringLiteral("/\\:*?\"<>|").contains(c)) {
            out += QLatin1Char('-');
        } else {
            out += c;
        }
    }

    // «..» y las secuencias de puntos no deben sobrevivir como componente.
    static const QRegularExpression dots(QStringLiteral("\\.{2,}"));
    out.replace(dots, QStringLiteral(" "));
    static const QRegularExpression spaces(QStringLiteral("\\s+"));
    out.replace(spaces, QStringLiteral(" "));
    static const QRegularExpression dashes(QStringLiteral("-{2,}"));
    out.replace(dashes, QStringLiteral("-"));

    // Bordes: sin espacios, puntos ni guiones sueltos.
    static const QRegularExpression edges(QStringLiteral("^[\\s.\\-]+|[\\s.\\-]+$"));
    out.replace(edges, QString());

    if (out.isEmpty()) return kFallback;
    if (isWindowsReserved(out)) out += QStringLiteral("-sesión");
    if (out.size() > kMaxLength) out = out.left(kMaxLength).trimmed();
    return out;
}

QString folderName(const QString& name, const QDateTime& createdAt) {
    return createdAt.toLocalTime().toString(QStringLiteral("yyyy-MM-dd")) + QLatin1Char(' ') +
           sanitize(name);
}

bool isSafeFileName(const QString& name) {
    if (name.isEmpty() || name == QLatin1String(".") || name == QLatin1String("..")) return false;
    // Con margen para «-NN» y «.part» dentro del límite de 255 bytes de los sistemas de archivos.
    if (name.toUtf8().size() > kMaxFileNameBytes) return false;
    for (const QChar c : name) {
        // «:» abre flujos alternativos en Windows y es separador en el Finder.
        if (c == QLatin1Char('/') || c == QLatin1Char('\\') || c == QLatin1Char(':') ||
            c.unicode() < 0x20 || QStringLiteral("*?\"<>|").contains(c))
            return false;
    }
    // «NUL.jpg» abre el dispositivo NUL en Windows: vale con cualquier extensión.
    if (isWindowsReserved(name.section(QLatin1Char('.'), 0, 0))) return false;
    // Windows quita en silencio los puntos y espacios finales.
    return !name.endsWith(QLatin1Char('.')) && !name.endsWith(QLatin1Char(' '));
}

}  // namespace tetherstudio::SessionName
