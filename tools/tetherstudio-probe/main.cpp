// tetherstudio-probe: diagnóstico de cámara por USB con libgphoto2 (Fase 0).
//
// Solo usa la API pública de libgphoto2 (gphoto2-camera.h y compañía). Ver
// docs/CLEAN-ROOM.md: nada de este archivo proviene del SDK de Sony.

#include <gphoto2/gphoto2-port-version.h>
#include <gphoto2/gphoto2-version.h>
#include <gphoto2/gphoto2.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <numeric>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

namespace {

std::atomic<bool> g_stop{false};

void onSignal(int) { g_stop = true; }

// ---------------------------------------------------------------------------
// Registro: consola + probe.log con marca de tiempo relativa.

class Log {
public:
    void open(const fs::path& file) { file_.open(file, std::ios::trunc); }

    void line(std::string_view text) {
        const double seconds = std::chrono::duration<double>(Clock::now() - start_).count();
        std::ostringstream out;
        out << '[' << std::fixed << std::setprecision(2) << std::setw(8) << seconds << " s] "
            << text;
        std::cout << out.str() << '\n' << std::flush;
        if (file_) file_ << out.str() << '\n' << std::flush;
    }

private:
    Clock::time_point start_ = Clock::now();
    std::ofstream file_;
};

Log g_log;
std::ofstream g_debug;

void onGphotoLog(GPLogLevel, const char* domain, const char* text, void*) {
    if (g_debug) g_debug << (domain ? domain : "-") << ": " << (text ? text : "") << std::endl;
}

void onContextError(GPContext*, const char* text, void*) {
    g_log.line(std::string("libgphoto2: ") + (text ? text : "error sin texto"));
}

// ---------------------------------------------------------------------------
// RAII sobre los objetos de libgphoto2.

struct ContextDeleter {
    void operator()(GPContext* c) const { gp_context_unref(c); }
};
struct ListDeleter {
    void operator()(CameraList* l) const { gp_list_free(l); }
};
struct FileDeleter {
    void operator()(CameraFile* f) const { gp_file_unref(f); }
};
struct WidgetDeleter {
    void operator()(CameraWidget* w) const { gp_widget_free(w); }
};
struct AbilitiesDeleter {
    void operator()(CameraAbilitiesList* a) const { gp_abilities_list_free(a); }
};
struct PortListDeleter {
    void operator()(GPPortInfoList* p) const { gp_port_info_list_free(p); }
};
// Los datos de los eventos los reserva libgphoto2 con malloc y deben liberarse
// con free (contrato de gp_camera_wait_for_event).
struct CFreeDeleter {
    void operator()(void* p) const { std::free(p); }
};

using ContextPtr = std::unique_ptr<GPContext, ContextDeleter>;
using ListPtr = std::unique_ptr<CameraList, ListDeleter>;
using FilePtr = std::unique_ptr<CameraFile, FileDeleter>;
using WidgetPtr = std::unique_ptr<CameraWidget, WidgetDeleter>;
using AbilitiesPtr = std::unique_ptr<CameraAbilitiesList, AbilitiesDeleter>;
using PortListPtr = std::unique_ptr<GPPortInfoList, PortListDeleter>;
using EventDataPtr = std::unique_ptr<void, CFreeDeleter>;

std::string describe(int code) {
    std::ostringstream out;
    out << gp_result_as_string(code) << " (" << code << ')';
    return out.str();
}

std::string hintFor(int code) {
    switch (code) {
        case GP_ERROR_IO_USB_CLAIM:
        case GP_ERROR_IO_LOCK:
#ifdef __APPLE__
            return "Otro proceso tiene la cámara. En macOS suele ser ptpcamerad: "
                   "cierra Fotos/Captura de Imagen y ejecuta `killall -9 ptpcamerad`.";
#else
            return "Otro proceso tiene la cámara (gvfs o similar). Ciérralo y reintenta.";
#endif
        case GP_ERROR_MODEL_NOT_FOUND:
            return "No hay cámara: revisa el cable USB y que la cámara esté en «PC Remote».";
        case GP_ERROR_CAMERA_BUSY:
            return "La cámara está ocupada: espera a que termine de grabar y reintenta.";
        default: return {};
    }
}

bool check(int code, std::string_view what) {
    if (code >= GP_OK) return true;
    std::string text = std::string(what) + " falló: " + describe(code);
    if (const auto hint = hintFor(code); !hint.empty()) text += " · " + hint;
    g_log.line(text);
    return false;
}

// ---------------------------------------------------------------------------
// Cámara abierta, con cierre garantizado.

struct Detected {
    std::string model;
    std::string port;
};

std::vector<Detected> autodetect(GPContext* ctx) {
    CameraList* raw = nullptr;
    if (!check(gp_list_new(&raw), "gp_list_new")) return {};
    ListPtr list(raw);
    const int count = gp_camera_autodetect(list.get(), ctx);
    if (!check(count, "gp_camera_autodetect")) return {};
    std::vector<Detected> found;
    for (int i = 0; i < count; ++i) {
        const char* name = nullptr;
        const char* value = nullptr;
        gp_list_get_name(list.get(), i, &name);
        gp_list_get_value(list.get(), i, &value);
        found.push_back({name ? name : "?", value ? value : "?"});
    }
    return found;
}

class OpenCamera {
public:
    OpenCamera(GPContext* ctx) : ctx_(ctx) {}
    ~OpenCamera() {
        if (camera_) {
            if (initialized_) gp_camera_exit(camera_, ctx_);
            gp_camera_unref(camera_);
        }
    }
    OpenCamera(const OpenCamera&) = delete;
    OpenCamera& operator=(const OpenCamera&) = delete;

    bool open(const Detected& target) {
        if (!check(gp_camera_new(&camera_), "gp_camera_new")) return false;

        CameraAbilitiesList* rawAbilities = nullptr;
        if (!check(gp_abilities_list_new(&rawAbilities), "gp_abilities_list_new")) return false;
        AbilitiesPtr abilities(rawAbilities);
        if (!check(gp_abilities_list_load(abilities.get(), ctx_), "gp_abilities_list_load"))
            return false;
        const int model = gp_abilities_list_lookup_model(abilities.get(), target.model.c_str());
        if (!check(model, "lookup_model")) return false;
        CameraAbilities a{};
        gp_abilities_list_get_abilities(abilities.get(), model, &a);
        if (!check(gp_camera_set_abilities(camera_, a), "set_abilities")) return false;

        GPPortInfoList* rawPorts = nullptr;
        if (!check(gp_port_info_list_new(&rawPorts), "gp_port_info_list_new")) return false;
        PortListPtr ports(rawPorts);
        if (!check(gp_port_info_list_load(ports.get()), "gp_port_info_list_load")) return false;
        const int port = gp_port_info_list_lookup_path(ports.get(), target.port.c_str());
        if (!check(port, "lookup_path")) return false;
        GPPortInfo info{};
        gp_port_info_list_get_info(ports.get(), port, &info);
        if (!check(gp_camera_set_port_info(camera_, info), "set_port_info")) return false;

        const auto t0 = Clock::now();
        if (!check(gp_camera_init(camera_, ctx_), "gp_camera_init")) return false;
        initialized_ = true;
        g_log.line("Conectada: " + target.model + " en " + target.port + " (init " +
                   std::to_string(ms(Clock::now() - t0)) + " ms)");
        return true;
    }

    Camera* get() const { return camera_; }

    static long long ms(Clock::duration d) {
        return std::chrono::duration_cast<std::chrono::milliseconds>(d).count();
    }

private:
    GPContext* ctx_;
    Camera* camera_ = nullptr;
    bool initialized_ = false;
};

// ---------------------------------------------------------------------------
// Descarga atómica: .part y luego rename; nunca pisa un archivo existente.

fs::path uniquePath(const fs::path& dir, const std::string& name) {
    fs::path candidate = dir / name;
    const auto stem = candidate.stem().string();
    const auto ext = candidate.extension().string();
    for (int n = 2; fs::exists(candidate); ++n)
        candidate = dir / (stem + "-" + std::to_string(n) + ext);
    return candidate;
}

struct Downloaded {
    fs::path path;
    unsigned long bytes = 0;
    long long millis = 0;
};

std::optional<Downloaded> download(GPContext* ctx, Camera* camera, const CameraFilePath& src,
                                   const fs::path& dir) {
    const auto t0 = Clock::now();
    CameraFile* raw = nullptr;
    if (!check(gp_file_new(&raw), "gp_file_new")) return std::nullopt;
    FilePtr file(raw);
    if (!check(
            gp_camera_file_get(camera, src.folder, src.name, GP_FILE_TYPE_NORMAL, file.get(), ctx),
            std::string("descargar ") + src.folder + "/" + src.name))
        return std::nullopt;

    const char* data = nullptr;
    unsigned long size = 0;
    if (!check(gp_file_get_data_and_size(file.get(), &data, &size), "get_data"))
        return std::nullopt;

    const fs::path target = uniquePath(dir, src.name);
    const fs::path part = target.string() + ".part";
    {
        std::ofstream out(part, std::ios::binary | std::ios::trunc);
        out.write(data, static_cast<std::streamsize>(size));
        if (!out) {
            g_log.line("No se pudo escribir " + part.string());
            return std::nullopt;
        }
    }
    std::error_code ec;
    fs::rename(part, target, ec);
    if (ec) {
        g_log.line("No se pudo renombrar " + part.string() + ": " + ec.message());
        return std::nullopt;
    }
    return Downloaded{target, size, OpenCamera::ms(Clock::now() - t0)};
}

// ---------------------------------------------------------------------------
// Configuración: árbol de widgets con valor actual y opciones.

void dumpWidget(CameraWidget* widget, int depth, std::ostream& out) {
    const char* name = nullptr;
    const char* label = nullptr;
    CameraWidgetType type{};
    gp_widget_get_name(widget, &name);
    gp_widget_get_label(widget, &label);
    gp_widget_get_type(widget, &type);

    const std::string indent(static_cast<size_t>(depth) * 2, ' ');
    out << indent << (name ? name : "?") << "  «" << (label ? label : "") << "»";

    switch (type) {
        case GP_WIDGET_TEXT:
        case GP_WIDGET_RADIO:
        case GP_WIDGET_MENU: {
            const char* value = nullptr;
            if (gp_widget_get_value(widget, &value) >= GP_OK) out << " = " << (value ? value : "");
            const int choices = gp_widget_count_choices(widget);
            if (choices > 0) {
                out << "  [";
                for (int i = 0; i < choices; ++i) {
                    const char* choice = nullptr;
                    gp_widget_get_choice(widget, i, &choice);
                    out << (i ? " | " : "") << (choice ? choice : "");
                }
                out << ']';
            }
            break;
        }
        case GP_WIDGET_RANGE: {
            float value = 0, min = 0, max = 0, step = 0;
            gp_widget_get_value(widget, &value);
            gp_widget_get_range(widget, &min, &max, &step);
            out << " = " << value << "  [" << min << ".." << max << " paso " << step << ']';
            break;
        }
        case GP_WIDGET_TOGGLE:
        case GP_WIDGET_DATE: {
            int value = 0;
            gp_widget_get_value(widget, &value);
            out << " = " << value;
            break;
        }
        default: break;
    }
    out << '\n';

    const int children = gp_widget_count_children(widget);
    for (int i = 0; i < children; ++i) {
        CameraWidget* child = nullptr;
        if (gp_widget_get_child(widget, i, &child) >= GP_OK) dumpWidget(child, depth + 1, out);
    }
}

// ---------------------------------------------------------------------------
// Comandos.

struct Options {
    std::string command;
    int seconds = 60;
    int count = 1;
    fs::path out = "probe-out";
    bool debug = false;
    std::string port;  ///< p. ej. «ptpip:192.168.2.31»: se salta la detección por USB
    std::string model = "PTP/IP Camera";
};

// Cámara elegida a mano con --port (red); vacío = detección automática por USB.
std::optional<Detected> g_manual;

void printHelp() {
    std::cout
        << "tetherstudio-probe " TETHERSTUDIO_VERSION " · libgphoto2 "
        << *gp_library_version(GP_VERSION_SHORT) << "\n\n"
        << "Uso:\n"
           "  tetherstudio-probe --list               cámaras detectadas\n"
           "  tetherstudio-probe --summary            resumen y configuración (config.txt)\n"
           "  tetherstudio-probe --capture [N]        dispara N veces desde el ordenador (1)\n"
           "  tetherstudio-probe --tether [segundos]  espera disparos de la cámara (60 s)\n"
           "  tetherstudio-probe --files              carpetas y archivos de la cámara "
           "(files.txt)\n\n"
           "Opciones:\n"
           "  --out DIR   carpeta de salida (probe-out)\n"
           "  --debug     registro completo de libgphoto2 en DIR/gphoto-debug.log\n"
           "  --port P    puerto fijo, p. ej. ptpip:192.168.2.31 (Wi-Fi); sin detección USB\n"
           "  --model M   modelo de libgphoto2 para --port («PTP/IP Camera»)\n";
}

int runList(GPContext* ctx) {
    const auto cameras = autodetect(ctx);
    if (cameras.empty()) {
        g_log.line("No se detectó ninguna cámara. " + hintFor(GP_ERROR_MODEL_NOT_FOUND));
        return 2;
    }
    for (const auto& c : cameras) g_log.line("Cámara: " + c.model + " · puerto " + c.port);
    return 0;
}

std::optional<Detected> firstCamera(GPContext* ctx) {
    if (g_manual) return g_manual;
    const auto cameras = autodetect(ctx);
    if (cameras.empty()) {
        g_log.line("No se detectó ninguna cámara. " + hintFor(GP_ERROR_MODEL_NOT_FOUND));
        return std::nullopt;
    }
    if (cameras.size() > 1) g_log.line("Hay varias cámaras; se usa la primera.");
    return cameras.front();
}

int runSummary(GPContext* ctx, const Options& opt) {
    const auto target = firstCamera(ctx);
    if (!target) return 2;
    OpenCamera camera(ctx);
    if (!camera.open(*target)) return 3;

    CameraText summary{};
    if (check(gp_camera_get_summary(camera.get(), &summary, ctx), "get_summary")) {
        std::ofstream(opt.out / "summary.txt") << summary.text;
        g_log.line("Resumen en " + (opt.out / "summary.txt").string());
    }

    CameraWidget* raw = nullptr;
    if (check(gp_camera_get_config(camera.get(), &raw, ctx), "get_config")) {
        WidgetPtr root(raw);
        std::ofstream config(opt.out / "config.txt");
        dumpWidget(root.get(), 0, config);
        g_log.line("Configuración en " + (opt.out / "config.txt").string());
    }
    return 0;
}

// Recorre las carpetas de la cámara (¿se ve la tarjeta en este modo?). Por carpeta:
// todos los nombres y, de los últimos, tamaño y fecha (pedirlos es lento por Wi-Fi).
constexpr int kFilesWithInfo = 5;
constexpr int kMaxFolderDepth = 8;

struct FilesCount {
    int folders = 0;
    int files = 0;
};

void listFolder(GPContext* ctx, Camera* camera, const std::string& folder, int depth,
                std::ofstream& out, FilesCount& count) {
    ++count.folders;
    CameraList* raw = nullptr;
    if (!check(gp_list_new(&raw), "list_new")) return;
    ListPtr files(raw);
    if (check(gp_camera_folder_list_files(camera, folder.c_str(), files.get(), ctx),
              "folder_list_files")) {
        const int n = gp_list_count(files.get());
        count.files += n;
        out << folder << "  (" << n << " archivos)\n";
        for (int i = 0; i < n; ++i) {
            const char* name = nullptr;
            gp_list_get_name(files.get(), i, &name);
            out << "  " << (name ? name : "?");
            CameraFileInfo info{};
            if (name && i >= n - kFilesWithInfo &&
                gp_camera_file_get_info(camera, folder.c_str(), name, &info, ctx) >= GP_OK) {
                if (info.file.fields & GP_FILE_INFO_SIZE) out << "  " << info.file.size << " bytes";
                if (info.file.fields & GP_FILE_INFO_MTIME) out << "  mtime " << info.file.mtime;
            }
            out << '\n';
        }
    }
    if (depth >= kMaxFolderDepth) return;
    if (!check(gp_list_new(&raw), "list_new")) return;
    ListPtr folders(raw);
    if (!check(gp_camera_folder_list_folders(camera, folder.c_str(), folders.get(), ctx),
               "folder_list_folders"))
        return;
    for (int i = 0; i < gp_list_count(folders.get()); ++i) {
        const char* name = nullptr;
        gp_list_get_name(folders.get(), i, &name);
        if (!name) continue;
        const std::string child = (folder == "/" ? "/" : folder + "/") + name;
        listFolder(ctx, camera, child, depth + 1, out, count);
    }
}

int runFiles(GPContext* ctx, const Options& opt) {
    const auto target = firstCamera(ctx);
    if (!target) return 2;
    OpenCamera camera(ctx);
    if (!camera.open(*target)) return 3;
    std::ofstream out(opt.out / "files.txt");
    if (!out) {
        g_log.line("No se pudo escribir " + (opt.out / "files.txt").string());
        return 5;
    }
    FilesCount count;
    listFolder(ctx, camera.get(), "/", 0, out, count);
    g_log.line("Carpetas: " + std::to_string(count.folders) + " · archivos: " +
               std::to_string(count.files) + " · lista en " + (opt.out / "files.txt").string());
    return count.files > 0 ? 0 : 4;
}

// Tras cada descarga, la a7C envía tarde un aviso de objeto nuevo (y luego de
// objeto quitado) para la foto ya transferida. Si no se consumen, el siguiente
// disparo lo toma por una foto nueva y pide un objeto inexistente (0x2009).
// Se vacían los avisos pendientes hasta que la cámara calla.
int drainEvents(GPContext* ctx, Camera* camera, int quietMillis, bool verbose) {
    int drained = 0;
    const auto limit = Clock::now() + std::chrono::seconds(3);
    while (Clock::now() < limit) {
        CameraEventType type{};
        void* rawData = nullptr;
        const int rc = gp_camera_wait_for_event(camera, quietMillis, &type, &rawData, ctx);
        EventDataPtr data(rawData);
        if (rc < GP_OK || type == GP_EVENT_TIMEOUT) break;
        ++drained;
        if (verbose && type == GP_EVENT_UNKNOWN && data)
            g_log.line(std::string("  aviso descartado: ") + static_cast<const char*>(data.get()));
    }
    return drained;
}

int runCapture(GPContext* ctx, const Options& opt) {
    const auto target = firstCamera(ctx);
    if (!target) return 2;
    OpenCamera camera(ctx);
    if (!camera.open(*target)) return 3;

    std::vector<long long> totals;
    int failures = 0;
    for (int shot = 1; shot <= opt.count && !g_stop; ++shot) {
        const auto t0 = Clock::now();
        CameraFilePath path{};
        if (!check(gp_camera_capture(camera.get(), GP_CAPTURE_IMAGE, &path, ctx), "capture")) {
            ++failures;
            continue;
        }
        const auto shutter = OpenCamera::ms(Clock::now() - t0);
        const auto saved = download(ctx, camera.get(), path, opt.out);
        if (!saved) {
            ++failures;
            continue;
        }
        const int drained = drainEvents(ctx, camera.get(), 300, opt.debug);
        const auto total = OpenCamera::ms(Clock::now() - t0);
        totals.push_back(total);
        if (opt.debug) g_log.line("  avisos vaciados: " + std::to_string(drained));
        g_log.line("#" + std::to_string(shot) + " " + saved->path.filename().string() + " · " +
                   std::to_string(saved->bytes / 1024) + " KB · disparo " +
                   std::to_string(shutter) + " ms · descarga " + std::to_string(saved->millis) +
                   " ms · total " + std::to_string(total) + " ms");
    }
    g_log.line("Disparos correctos: " + std::to_string(totals.size()) + " de " +
               std::to_string(opt.count) + " · fallidos: " + std::to_string(failures));
    if (!totals.empty()) {
        const auto [mn, mx] = std::minmax_element(totals.begin(), totals.end());
        const auto avg = std::accumulate(totals.begin(), totals.end(), 0LL) /
                         static_cast<long long>(totals.size());
        g_log.line("Total ms · min " + std::to_string(*mn) + " · media " + std::to_string(avg) +
                   " · máx " + std::to_string(*mx));
    }
    return failures == 0 ? 0 : 4;
}

int runTether(GPContext* ctx, const Options& opt) {
    const auto target = firstCamera(ctx);
    if (!target) return 2;
    OpenCamera camera(ctx);
    if (!camera.open(*target)) return 3;

    g_log.line("Esperando disparos durante " + std::to_string(opt.seconds) +
               " s. Dispara desde la cámara (Ctrl+C para terminar).");

    const auto deadline = Clock::now() + std::chrono::seconds(opt.seconds);
    std::vector<long long> latencies;
    unsigned long long totalBytes = 0;
    int failures = 0;
    int eventErrors = 0;
    int consecutiveErrors = 0;

    while (!g_stop && Clock::now() < deadline) {
        CameraEventType type{};
        void* rawData = nullptr;
        const int rc = gp_camera_wait_for_event(camera.get(), 1000, &type, &rawData, ctx);
        EventDataPtr data(rawData);
        if (rc < GP_OK) {
            ++eventErrors;
            ++consecutiveErrors;
            check(rc, "wait_for_event");
            // Un error de E/S puede ser pasajero (la cámara ocupada escribiendo):
            // se corta solo si la cámara desaparece o los errores no paran.
            if (rc == GP_ERROR_IO_USB_FIND || rc == GP_ERROR_MODEL_NOT_FOUND ||
                consecutiveErrors >= 10) {
                g_log.line("Se perdió la cámara.");
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            continue;
        }
        consecutiveErrors = 0;
        switch (type) {
            case GP_EVENT_FILE_ADDED: {
                const auto* path = static_cast<const CameraFilePath*>(data.get());
                g_log.line(std::string("Foto nueva: ") + path->folder + "/" + path->name);
                const auto saved = download(ctx, camera.get(), *path, opt.out);
                if (!saved) {
                    ++failures;
                    break;
                }
                latencies.push_back(saved->millis);
                totalBytes += saved->bytes;
                g_log.line("  → " + saved->path.filename().string() + " · " +
                           std::to_string(saved->bytes / 1024) + " KB · " +
                           std::to_string(saved->millis) + " ms");
                break;
            }
            case GP_EVENT_FOLDER_ADDED: {
                const auto* path = static_cast<const CameraFilePath*>(data.get());
                g_log.line(std::string("Carpeta nueva: ") + path->folder + "/" + path->name);
                break;
            }
            case GP_EVENT_CAPTURE_COMPLETE: g_log.line("Captura completa."); break;
            case GP_EVENT_UNKNOWN:
                if (opt.debug && data)
                    g_log.line(std::string("Evento: ") + static_cast<const char*>(data.get()));
                break;
            default: break;
        }
    }

    g_log.line("Fotos recibidas: " + std::to_string(latencies.size()) + " · fallidas: " +
               std::to_string(failures) + " · errores de evento: " + std::to_string(eventErrors) +
               " · " + std::to_string(totalBytes / (1024 * 1024)) + " MB");
    if (!latencies.empty()) {
        const auto [mn, mx] = std::minmax_element(latencies.begin(), latencies.end());
        const auto avg = std::accumulate(latencies.begin(), latencies.end(), 0LL) /
                         static_cast<long long>(latencies.size());
        g_log.line("Descarga ms · min " + std::to_string(*mn) + " · media " + std::to_string(avg) +
                   " · máx " + std::to_string(*mx));
    }
    return (failures == 0 && !latencies.empty()) ? 0 : 6;
}

std::optional<Options> parse(int argc, char** argv) {
    Options opt;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        auto next = [&]() -> std::optional<std::string> {
            if (i + 1 < argc && argv[i + 1][0] != '-') return std::string(argv[++i]);
            return std::nullopt;
        };
        if (arg == "--list" || arg == "--summary" || arg == "--files") {
            opt.command = arg;
        } else if (arg == "--capture") {
            opt.command = arg;
            if (const auto v = next()) {
                try {
                    opt.count = std::clamp(std::stoi(*v), 1, 500);
                } catch (...) {
                    std::cerr << "Número de disparos inválido: " << *v << '\n';
                    return std::nullopt;
                }
            }
        } else if (arg == "--tether") {
            opt.command = arg;
            if (const auto v = next()) {
                try {
                    opt.seconds = std::max(1, std::stoi(*v));
                } catch (...) {
                    std::cerr << "Segundos inválidos: " << *v << '\n';
                    return std::nullopt;
                }
            }
        } else if (arg == "--out") {
            const auto v = next();
            if (!v) {
                std::cerr << "--out necesita una carpeta\n";
                return std::nullopt;
            }
            opt.out = *v;
        } else if (arg == "--port" || arg == "--model") {
            const auto v = next();
            if (!v) {
                std::cerr << arg << " necesita un valor\n";
                return std::nullopt;
            }
            (arg == "--port" ? opt.port : opt.model) = *v;
        } else if (arg == "--debug") {
            opt.debug = true;
        } else if (arg == "--help" || arg == "-h") {
            return std::nullopt;
        } else {
            std::cerr << "Opción desconocida: " << arg << '\n';
            return std::nullopt;
        }
    }
    if (opt.command.empty()) return std::nullopt;
    return opt;
}

}  // namespace

int main(int argc, char** argv) {
    const auto options = parse(argc, argv);
    if (!options) {
        printHelp();
        return 1;
    }

    std::error_code ec;
    fs::create_directories(options->out, ec);
    if (ec) {
        std::cerr << "No se pudo crear " << options->out << ": " << ec.message() << '\n';
        return 1;
    }
    g_log.open(options->out / "probe.log");
    g_log.line("tetherstudio-probe " TETHERSTUDIO_VERSION " · libgphoto2 " +
               std::string(*gp_library_version(GP_VERSION_SHORT)) + " · " + options->command);

    std::signal(SIGINT, onSignal);
    std::signal(SIGTERM, onSignal);

    int logId = -1;
    if (options->debug) {
        g_debug.open(options->out / "gphoto-debug.log", std::ios::trunc);
        logId = gp_log_add_func(GP_LOG_ALL, onGphotoLog, nullptr);
    }

    if (!options->port.empty()) {
        g_manual = Detected{options->model, options->port};
        g_log.line("Cámara fija: " + options->model + " en " + options->port);
    }
    ContextPtr ctx(gp_context_new());
    gp_context_set_error_func(ctx.get(), onContextError, nullptr);

    int code = 1;
    if (options->command == "--list" && !g_manual)
        code = runList(ctx.get());
    else if (options->command == "--list")
        code = 0;
    else if (options->command == "--summary")
        code = runSummary(ctx.get(), *options);
    else if (options->command == "--capture")
        code = runCapture(ctx.get(), *options);
    else if (options->command == "--files")
        code = runFiles(ctx.get(), *options);
    else if (options->command == "--tether")
        code = runTether(ctx.get(), *options);

    if (logId >= 0) gp_log_remove_func(logId);
    g_log.line("Código de salida " + std::to_string(code));
    return code;
}
