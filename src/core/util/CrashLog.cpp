#include "core/util/CrashLog.h"

#include <QDir>
#include <QFile>
#include <QtGlobal>
#include <atomic>
#include <csignal>
#include <cstring>

#if defined(Q_OS_UNIX)
#include <execinfo.h>
#include <fcntl.h>
#include <unistd.h>

#include <ctime>
#elif defined(Q_OS_WIN)
#include <windows.h>

#include <cstdlib>
#endif

namespace tetherstudio::CrashLog {

namespace {

// Todo lo que usa el manejador se prepara antes, en memoria fija: dentro de un
// fallo no se reserva memoria ni se usa Qt.
std::atomic_bool g_inHandler{false};
constexpr int kMaxFrames = 62;  // CaptureStackBackTrace admite menos de 63
constexpr qsizetype kMaxDirChars = 1024 - 64;

using NumberBuffer = char[24];

// Entero sin signo a texto, sin printf (no es seguro dentro de un fallo).
const char* toDecimal(unsigned long long v, NumberBuffer& buf) {
    int i = int(sizeof(buf));
    buf[--i] = '\0';
    do {
        buf[--i] = char('0' + v % 10);
        v /= 10;
    } while (v && i > 0);
    return buf + i;
}

[[maybe_unused]] const char* toHex(unsigned long long v, NumberBuffer& buf) {
    int i = int(sizeof(buf));
    buf[--i] = '\0';
    do {
        const int digit = int(v & 0xF);
        buf[--i] = char(digit < 10 ? '0' + digit : 'a' + digit - 10);
        v >>= 4;
    } while (v && i > 2);
    buf[--i] = 'x';
    buf[--i] = '0';
    return buf + i;
}

const char* signalName(int sig) {
    switch (sig) {
        case SIGSEGV: return "SIGSEGV (acceso a memoria inválida)";
        case SIGABRT: return "SIGABRT (abort)";
#if defined(SIGBUS)
        case SIGBUS: return "SIGBUS (error de bus)";
#endif
        case SIGILL: return "SIGILL (instrucción ilegal)";
        case SIGFPE: return "SIGFPE (error aritmético)";
        default: return "señal desconocida";
    }
}

constexpr const char* kHeader = "Reveluz Capture se cerró por un fallo.\n";

#if defined(Q_OS_UNIX)

char g_dir[1024] = {};

void writeStr(int fd, const char* s) {
    if (fd >= 0 && s) (void)::write(fd, s, std::strlen(s));
}

void handler(int sig) {
    if (!g_inHandler.exchange(true)) {
        char path[1100];
        std::strcpy(path, g_dir);
        std::strcat(path, "/crash-");
        NumberBuffer stamp;
        std::strcat(path, toDecimal(static_cast<unsigned long long>(::time(nullptr)), stamp));
        std::strcat(path, ".log");
        const int fd = ::open(path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
        NumberBuffer number;
        writeStr(fd, kHeader);
        writeStr(fd, "Señal: ");
        writeStr(fd, signalName(sig));
        writeStr(fd, " (");
        writeStr(fd, toDecimal(static_cast<unsigned long long>(sig), number));
        writeStr(fd, ")\nPila:\n");
        void* frames[kMaxFrames];
        const int n = ::backtrace(frames, kMaxFrames);
        if (fd >= 0) ::backtrace_symbols_fd(frames, n, fd);
        if (fd >= 0) ::close(fd);
    }
    // Se deja el comportamiento normal: el sistema termina el proceso (y su informe).
    ::signal(sig, SIG_DFL);
    ::raise(sig);
}

constexpr int kSignals[] = {SIGSEGV, SIGABRT, SIGBUS, SIGILL, SIGFPE};

bool storeDir(const QString& absolute) {
    const QByteArray encoded = QFile::encodeName(absolute);
    if (encoded.size() >= kMaxDirChars) return false;
    std::memcpy(g_dir, encoded.constData(), size_t(encoded.size()));
    g_dir[encoded.size()] = '\0';
    return true;
}

void installHandlers() {
    // La pila se precarga aquí: la primera llamada a backtrace() puede reservar memoria.
    void* warm[1];
    ::backtrace(warm, 1);
    for (const int sig : kSignals) ::signal(sig, handler);
}

#elif defined(Q_OS_WIN)

wchar_t g_dir[1024] = {};
LPTOP_LEVEL_EXCEPTION_FILTER g_previousFilter = nullptr;

void writeStr(HANDLE file, const char* s) {
    if (file == INVALID_HANDLE_VALUE || !s) return;
    DWORD written = 0;
    (void)::WriteFile(file, s, DWORD(std::strlen(s)), &written, nullptr);
}

// Segundos desde 1970, sin la biblioteca de C (que puede reservar memoria).
unsigned long long unixSeconds() {
    FILETIME ft;
    ::GetSystemTimeAsFileTime(&ft);
    const unsigned long long ticks =
        (static_cast<unsigned long long>(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
    constexpr unsigned long long kEpochTicks = 116444736000000000ULL;  // 1601 → 1970
    constexpr unsigned long long kTicksPerSecond = 10000000ULL;
    return ticks > kEpochTicks ? (ticks - kEpochTicks) / kTicksPerSecond : 0;
}

HANDLE openReport() {
    wchar_t path[1100];
    size_t n = std::wcslen(g_dir);
    std::wmemcpy(path, g_dir, n);
    for (const wchar_t c : L"\\crash-") {
        if (c) path[n++] = c;
    }
    NumberBuffer stamp;
    for (const char* p = toDecimal(unixSeconds(), stamp); *p; ++p) path[n++] = wchar_t(*p);
    for (const wchar_t c : L".log") path[n++] = c;  // copia también el '\0' final
    return ::CreateFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                         nullptr);
}

/// Escribe el informe. Las direcciones de la pila se leen restando la base del
/// ejecutable, que también se anota.
void writeReport(const char* cause, unsigned long long code) {
    const HANDLE file = openReport();
    NumberBuffer number;
    writeStr(file, kHeader);
    writeStr(file, "Causa: ");
    writeStr(file, cause);
    writeStr(file, " (código ");
    writeStr(file, toHex(code, number));
    writeStr(file, ")\nBase del ejecutable: ");
    writeStr(file,
             toHex(reinterpret_cast<unsigned long long>(::GetModuleHandleW(nullptr)), number));
    writeStr(file, "\nPila:\n");
    void* frames[kMaxFrames];
    const USHORT count = ::CaptureStackBackTrace(0, kMaxFrames, frames, nullptr);
    for (USHORT i = 0; i < count; ++i) {
        writeStr(file, "  ");
        writeStr(file, toHex(reinterpret_cast<unsigned long long>(frames[i]), number));
        writeStr(file, "\n");
    }
    if (file != INVALID_HANDLE_VALUE) ::CloseHandle(file);
}

const char* exceptionName(DWORD code) {
    switch (code) {
        case EXCEPTION_ACCESS_VIOLATION:
            return "EXCEPTION_ACCESS_VIOLATION (acceso a memoria inválida)";
        case EXCEPTION_STACK_OVERFLOW: return "EXCEPTION_STACK_OVERFLOW (pila desbordada)";
        case EXCEPTION_ILLEGAL_INSTRUCTION:
            return "EXCEPTION_ILLEGAL_INSTRUCTION (instrucción ilegal)";
        case EXCEPTION_INT_DIVIDE_BY_ZERO:
            return "EXCEPTION_INT_DIVIDE_BY_ZERO (división por cero)";
        case EXCEPTION_IN_PAGE_ERROR: return "EXCEPTION_IN_PAGE_ERROR (no se pudo leer del disco)";
        default: return "excepción no controlada";
    }
}

LONG WINAPI onException(EXCEPTION_POINTERS* info) {
    if (!g_inHandler.exchange(true)) {
        const DWORD code = info && info->ExceptionRecord ? info->ExceptionRecord->ExceptionCode : 0;
        writeReport(exceptionName(code), code);
    }
    // Sigue el comportamiento normal: Windows termina el proceso.
    return g_previousFilter ? g_previousFilter(info) : EXCEPTION_CONTINUE_SEARCH;
}

void onSignal(int sig) {
    if (!g_inHandler.exchange(true))
        writeReport(signalName(sig), static_cast<unsigned long long>(sig));
    std::signal(sig, SIG_DFL);
    std::raise(sig);
}

bool storeDir(const QString& absolute) {
    const QString native = QDir::toNativeSeparators(absolute);
    if (native.size() >= kMaxDirChars) return false;
    for (qsizetype i = 0; i < native.size(); ++i) g_dir[i] = wchar_t(native.at(i).unicode());
    g_dir[native.size()] = L'\0';
    return true;
}

void installHandlers() {
    void* warm[1];
    (void)::CaptureStackBackTrace(0, 1, warm, nullptr);
    // abort() no abre la ventana de «Microsoft Visual C++ Runtime»: deja el informe y sale.
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    g_previousFilter = ::SetUnhandledExceptionFilter(onException);
    // Las excepciones de Windows (acceso inválido…) van por el filtro; abort() por la señal.
    std::signal(SIGABRT, onSignal);
}

#endif

}  // namespace

#if defined(Q_OS_UNIX) || defined(Q_OS_WIN)
QString install(const QString& dir) {
    QDir().mkpath(dir);
    const QString absolute = QDir(dir).absolutePath();
    if (!storeDir(absolute)) return {};
    installHandlers();
    return absolute;
}
#else
QString install(const QString&) { return {}; }
#endif

}  // namespace tetherstudio::CrashLog
