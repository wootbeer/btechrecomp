// Add to Steam: adds this copy of the game to the player's Steam library as
// a non-Steam game, with artwork from SteamGridDB. Adapted from
// btgarecomp's src/main/steam_shortcut.cpp (from the Rage Wars port).
//
// Steam keeps non-Steam games in userdata/<account>/config/shortcuts.vdf, a
// binary VDF file: nested maps of typed key/value pairs. Steam reads it when
// it starts and writes its own copy back when it exits, so it's only changed
// while Steam is closed. The shortcut's app ID (which names its artwork in
// config/grid/) is the CRC-32 of its Exe and AppName fields with the top bit
// set, as Steam computes it for shortcuts added through its own menu.
#include "steam.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#include <urlmon.h>
#else
#include <csignal>
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>
#endif
#if defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

#include <SDL2/SDL.h>

// Private copies of stb (recomp-ui keeps its own static ones too).
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#include "third_party/stb_image.h"
#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "third_party/stb_image_write.h"

namespace fs = std::filesystem;

namespace {
    const char* const kAppName = "BattleTech: A Game of Armored Combat";

    // Steam's artwork for the shortcut, from SteamGridDB: a square or
    // portrait cover and a wide banner, downloaded only when the player adds
    // the game, straight into their Steam folder: none of it is part of this
    // project. Each of Steam's pieces is made from one of them at its own
    // size (see compose()) and saved in config/grid/ as <app ID><suffix>.jpg.
    // Chosen by the owner. An empty one is skipped (Steam shows its plain
    // placeholder there).
    const char* const kArtUrls[] = {
        "https://cdn2.steamgriddb.com/grid/5c3ac993e512cabfced4adbb5589d57d.jpg", // cover (square, 1024x1024)
        "https://cdn2.steamgriddb.com/grid/74bda8d311e42985bbca3695e48e871b.png", // wide banner (920x430)
    };
    struct ArtPiece {
        const char* suffix;
        int source; // index in kArtUrls
        int width;
        int height;
    };
    const ArtPiece kArt[] = {
        { "p", 0, 600, 900 },       // capsule (portrait cover)
        { "", 1, 920, 430 },        // wide capsule
        { "_hero", 1, 1920, 620 },  // banner across the game's page
    };

    // --- Binary VDF ----------------------------------------------------------

    enum : uint8_t {
        kMap = 0x00,
        kString = 0x01,
        kInt32 = 0x02,
        kFloat = 0x03,
        kPointer = 0x04,
        kColor = 0x06,
        kUint64 = 0x07,
        kEnd = 0x08,
        kInt64 = 0x0A,
    };

    struct Node {
        uint8_t type = kMap;
        std::string key;
        std::string text;            // kString
        std::array<uint8_t, 8> raw{}; // the other scalars, as stored
        std::vector<Node> children;   // kMap

        Node* find(const std::string& name) {
            for (Node& child : children) {
                if (child.key == name) {
                    return &child;
                }
            }
            return nullptr;
        }
    };

    size_t scalar_size(uint8_t type) {
        switch (type) {
            case kInt32: case kFloat: case kPointer: case kColor: return 4;
            case kUint64: case kInt64: return 8;
            default: return 0;
        }
    }

    bool read_cstring(const std::vector<uint8_t>& data, size_t& pos, std::string& out) {
        size_t end = pos;
        while (end < data.size() && data[end] != 0) {
            end++;
        }
        if (end >= data.size()) {
            return false;
        }
        out.assign(reinterpret_cast<const char*>(data.data() + pos), end - pos);
        pos = end + 1;
        return true;
    }

    // Reads a map's entries up to its end marker.
    bool read_map(const std::vector<uint8_t>& data, size_t& pos, Node& map) {
        while (pos < data.size()) {
            uint8_t type = data[pos++];
            if (type == kEnd) {
                return true;
            }
            Node node;
            node.type = type;
            if (!read_cstring(data, pos, node.key)) {
                return false;
            }
            if (type == kMap) {
                if (!read_map(data, pos, node)) {
                    return false;
                }
            }
            else if (type == kString) {
                if (!read_cstring(data, pos, node.text)) {
                    return false;
                }
            }
            else {
                size_t size = scalar_size(type);
                if (size == 0 || pos + size > data.size()) {
                    return false;
                }
                std::copy(data.begin() + pos, data.begin() + pos + size, node.raw.begin());
                pos += size;
            }
            map.children.push_back(std::move(node));
        }
        return false;
    }

    void write_map(std::vector<uint8_t>& out, const Node& map) {
        for (const Node& node : map.children) {
            out.push_back(node.type);
            out.insert(out.end(), node.key.begin(), node.key.end());
            out.push_back(0);
            if (node.type == kMap) {
                write_map(out, node);
            }
            else if (node.type == kString) {
                out.insert(out.end(), node.text.begin(), node.text.end());
                out.push_back(0);
            }
            else {
                size_t size = scalar_size(node.type);
                out.insert(out.end(), node.raw.begin(), node.raw.begin() + size);
            }
        }
        out.push_back(kEnd);
    }

    Node string_node(const std::string& key, const std::string& value) {
        Node node;
        node.type = kString;
        node.key = key;
        node.text = value;
        return node;
    }

    Node int_node(const std::string& key, uint32_t value) {
        Node node;
        node.type = kInt32;
        node.key = key;
        for (int i = 0; i < 4; i++) {
            node.raw[i] = (uint8_t)(value >> (8 * i)); // little-endian
        }
        return node;
    }

    uint32_t crc32(const std::string& text) {
        uint32_t crc = 0xFFFFFFFFu;
        for (unsigned char c : text) {
            crc ^= c;
            for (int bit = 0; bit < 8; bit++) {
                crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
            }
        }
        return ~crc;
    }

    // --- This copy and Steam ---------------------------------------------------

    std::string utf8(const fs::path& path);

    fs::path this_exe() {
#if defined(_WIN32)
        std::wstring buffer(MAX_PATH, L'\0');
        for (;;) {
            DWORD length = GetModuleFileNameW(nullptr, buffer.data(), (DWORD)buffer.size());
            if (length < buffer.size()) {
                buffer.resize(length);
                return fs::path(buffer);
            }
            buffer.resize(buffer.size() * 2);
        }
#elif defined(__APPLE__)
        uint32_t size = 0;
        _NSGetExecutablePath(nullptr, &size);
        std::string buffer(size, '\0');
        if (size == 0 || _NSGetExecutablePath(buffer.data(), &size) != 0) return {};
        std::error_code ec;
        fs::path path = fs::canonical(buffer.c_str(), ec);
        return ec ? fs::path(buffer.c_str()) : path;
#else
        std::error_code ec;
        fs::path self = fs::read_symlink("/proc/self/exe", ec);
        // The AppImage itself, not the program inside it (mounted at a
        // different place each run). Only when this program is the one
        // inside it: an AppImage front end can pass its own APPIMAGE on.
        const char* appimage = std::getenv("APPIMAGE");
        const char* appdir = std::getenv("APPDIR");
        if (appimage && appdir && appdir[0] && !self.empty() &&
            utf8(self).rfind(std::string(appdir) + "/", 0) == 0) {
            return fs::path(appimage);
        }
        // A tar build starts through run.sh, which puts its lib/ on the path.
        if (!self.empty() && fs::exists(self.parent_path() / "run.sh", ec)) {
            return self.parent_path() / "run.sh";
        }
        return self;
#endif
    }

    // A path as UTF-8 text (what Steam's files hold).
    std::string utf8(const fs::path& path) {
        auto text = path.u8string();
        return std::string(text.begin(), text.end());
    }

    std::string quoted(const fs::path& path) {
        return "\"" + utf8(path) + "\"";
    }

    bool numeric(const std::string& name) {
        return !name.empty() && name.find_first_not_of("0123456789") == std::string::npos;
    }

#if defined(_WIN32)
    std::wstring registry_string(const wchar_t* key, const wchar_t* value) {
        wchar_t buffer[1024];
        DWORD size = sizeof(buffer);
        if (RegGetValueW(HKEY_CURRENT_USER, key, value, RRF_RT_REG_SZ, nullptr, buffer, &size) != ERROR_SUCCESS) {
            return {};
        }
        return buffer;
    }

    DWORD registry_dword(const wchar_t* key, const wchar_t* value) {
        DWORD data = 0;
        DWORD size = sizeof(data);
        if (RegGetValueW(HKEY_CURRENT_USER, key, value, RRF_RT_REG_DWORD, nullptr, &data, &size) != ERROR_SUCCESS) {
            return 0;
        }
        return data;
    }
#endif

    std::vector<uint8_t> read_file(const fs::path& path, bool* ok = nullptr) {
        std::ifstream file(path, std::ios::binary);
        std::vector<uint8_t> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        if (ok) {
            std::error_code ec;
            auto size = fs::file_size(path, ec);
            *ok = file.is_open() && !file.bad() && !ec && size == data.size();
        }
        return data;
    }

#if !defined(_WIN32)
    // Runs a program (no shell) with the AppImage's libraries off its path
    // and its output dropped; true when it exits 0.
    bool run_quietly(std::vector<std::string> args) {
        std::vector<char*> argv;
        for (std::string& a : args) argv.push_back(a.data());
        argv.push_back(nullptr);
        pid_t pid = fork();
        if (pid < 0) return false;
        if (pid == 0) {
            unsetenv("LD_LIBRARY_PATH");
            unsetenv("LD_PRELOAD");
            int null = open("/dev/null", O_RDWR);
            if (null >= 0) { dup2(null, 1); dup2(null, 2); }
            execvp(argv[0], argv.data());
            _exit(127);
        }
        int status = 0;
        while (waitpid(pid, &status, 0) < 0) {
            if (errno != EINTR) return false;
        }
        return WIFEXITED(status) && WEXITSTATUS(status) == 0;
    }
#endif

    // Downloads `url` (empty on failure).
    std::vector<uint8_t> download(const std::string& url) {
        std::error_code ec;
        fs::path tmp = fs::temp_directory_path(ec);
#if defined(_WIN32)
        if (ec || tmp.empty()) {
            return {};
        }
#else
        if (ec || tmp.empty()) {
            tmp = "/tmp";
        }
        // A private folder (mkdtemp): nobody can plant a link at the file's name.
        std::string pattern = utf8(tmp / "btech-art-XXXXXX");
        if (mkdtemp(pattern.data()) == nullptr) {
            return {};
        }
        fs::path folder = pattern;
#endif
#if defined(_WIN32)
        fs::path temp = tmp / ("btech-art-" + std::to_string(std::hash<std::string>{}(url)));
#else
        fs::path temp = folder / "art";
#endif
#if defined(_WIN32)
        std::wstring wide_url(url.begin(), url.end());
        if (URLDownloadToFileW(nullptr, wide_url.c_str(), temp.c_str(), 0, nullptr) != S_OK) {
            return {};
        }
#else
        // The system's curl (or wget), without the AppImage's bundled
        // libraries on its path.
        std::string out = utf8(temp);
        if (!run_quietly({ "curl", "-fsSL", "--max-time", "30", "-o", out, url }) &&
            !run_quietly({ "wget", "-q", "-T", "30", "-O", out, url })) {
            fs::remove_all(folder, ec);
            return {};
        }
#endif
        std::vector<uint8_t> data = read_file(temp);
#if defined(_WIN32)
        fs::remove(temp, ec);
#else
        fs::remove_all(folder, ec);
#endif
        return data;
    }

    struct Image {
        int width = 0;
        int height = 0;
        std::vector<uint8_t> rgb;
    };

    // Bilinear scale of `src` to w x h.
    Image scaled(const Image& src, int w, int h) {
        Image out{ w, h, std::vector<uint8_t>((size_t)w * h * 3) };
        for (int y = 0; y < h; y++) {
            float sy = std::max(0.0f, (y + 0.5f) * src.height / h - 0.5f);
            int y0 = std::min((int)sy, src.height - 1), y1 = std::min(y0 + 1, src.height - 1);
            float fy = sy - y0;
            for (int x = 0; x < w; x++) {
                float sx = std::max(0.0f, (x + 0.5f) * src.width / w - 0.5f);
                int x0 = std::min((int)sx, src.width - 1), x1 = std::min(x0 + 1, src.width - 1);
                float fx = sx - x0;
                for (int c = 0; c < 3; c++) {
                    auto at = [&](int px, int py) { return (float)src.rgb[((size_t)py * src.width + px) * 3 + c]; };
                    float top = at(x0, y0) + (at(x1, y0) - at(x0, y0)) * fx;
                    float bottom = at(x0, y1) + (at(x1, y1) - at(x0, y1)) * fx;
                    out.rgb[((size_t)y * w + x) * 3 + c] = (uint8_t)(top + (bottom - top) * fy + 0.5f);
                }
            }
        }
        return out;
    }

    // `src` shrunk to w x h by averaging the pixels each new one covers.
    Image shrunk(const Image& src, int w, int h) {
        Image out{ w, h, std::vector<uint8_t>((size_t)w * h * 3) };
        for (int y = 0; y < h; y++) {
            int y0 = y * src.height / h, y1 = std::max(y0 + 1, (y + 1) * src.height / h);
            for (int x = 0; x < w; x++) {
                int x0 = x * src.width / w, x1 = std::max(x0 + 1, (x + 1) * src.width / w);
                for (int c = 0; c < 3; c++) {
                    uint64_t sum = 0;
                    for (int sy = y0; sy < y1; sy++) {
                        for (int sx = x0; sx < x1; sx++) {
                            sum += src.rgb[((size_t)sy * src.width + sx) * 3 + c];
                        }
                    }
                    out.rgb[((size_t)y * w + x) * 3 + c] = (uint8_t)(sum / ((uint64_t)(y1 - y0) * (x1 - x0)));
                }
            }
        }
        return out;
    }

    // A 3x3 box blur, twice.
    Image softened(Image image) {
        for (int pass = 0; pass < 2; pass++) {
            Image out = image;
            for (int y = 0; y < image.height; y++) {
                for (int x = 0; x < image.width; x++) {
                    for (int c = 0; c < 3; c++) {
                        int sum = 0, count = 0;
                        for (int dy = -1; dy <= 1; dy++) {
                            for (int dx = -1; dx <= 1; dx++) {
                                int px = x + dx, py = y + dy;
                                if (px >= 0 && py >= 0 && px < image.width && py < image.height) {
                                    sum += image.rgb[((size_t)py * image.width + px) * 3 + c];
                                    count++;
                                }
                            }
                        }
                        out.rgb[((size_t)y * image.width + x) * 3 + c] = (uint8_t)(sum / count);
                    }
                }
            }
            image = std::move(out);
        }
        return image;
    }

    // One of Steam's pieces from a picture of another shape: the picture whole
    // in the middle, over a blurred and darkened copy of it filling the rest.
    Image compose(const Image& cover, int w, int h) {
        float fill = std::max((float)w / cover.width, (float)h / cover.height);
        int fill_w = (int)(cover.width * fill + 0.5f), fill_h = (int)(cover.height * fill + 0.5f);
        // Blurred: shrunk to a few dozen pixels (averaging), softened, and
        // scaled back up.
        Image back = scaled(softened(shrunk(cover, std::max(1, fill_w / 24), std::max(1, fill_h / 24))), fill_w, fill_h);
        Image out{ w, h, std::vector<uint8_t>((size_t)w * h * 3) };
        int ox = (fill_w - w) / 2, oy = (fill_h - h) / 2;
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                for (int c = 0; c < 3; c++) {
                    out.rgb[((size_t)y * w + x) * 3 + c] = back.rgb[((size_t)(y + oy) * fill_w + (x + ox)) * 3 + c] * 2 / 5;
                }
            }
        }
        float fit = std::min((float)w / cover.width, (float)h / cover.height);
        Image front = scaled(cover, (int)(cover.width * fit + 0.5f), (int)(cover.height * fit + 0.5f));
        int fx = (w - front.width) / 2, fy = (h - front.height) / 2;
        for (int y = 0; y < front.height; y++) {
            std::copy_n(&front.rgb[(size_t)y * front.width * 3], (size_t)front.width * 3, &out.rgb[((size_t)(y + fy) * w + fx) * 3]);
        }
        return out;
    }

    void append_bytes(void* context, void* data, int size) {
        auto* out = static_cast<std::vector<uint8_t>*>(context);
        out->insert(out->end(), static_cast<uint8_t*>(data), static_cast<uint8_t*>(data) + size);
    }
}

std::optional<btech_steam::Location> btech_steam::locate() {
    std::vector<fs::path> candidates;
#if defined(_WIN32)
    std::wstring registered = registry_string(L"Software\\Valve\\Steam", L"SteamPath");
    if (!registered.empty()) {
        candidates.emplace_back(registered);
    }
    candidates.emplace_back(L"C:\\Program Files (x86)\\Steam");
#elif defined(__ANDROID__)
    // No Steam on Android.
#elif defined(__APPLE__)
    if (const char* home = std::getenv("HOME")) {
        candidates.emplace_back(fs::path(home) / "Library/Application Support/Steam");
    }
#else
    if (const char* home = std::getenv("HOME")) {
        candidates.emplace_back(fs::path(home) / ".steam/steam");
        candidates.emplace_back(fs::path(home) / ".local/share/Steam");
        candidates.emplace_back(fs::path(home) / ".var/app/com.valvesoftware.Steam/.local/share/Steam");
    }
#endif
    std::error_code ec;
    for (const fs::path& root : candidates) {
        fs::path userdata = root / "userdata";
        if (!fs::is_directory(userdata, ec)) {
            continue;
        }
        Location location;
        location.root = fs::canonical(root, ec);
        if (ec) {
            location.root = root;
        }
        for (const auto& entry : fs::directory_iterator(userdata, ec)) {
            std::string name = utf8(entry.path().filename());
            // "0" is a placeholder folder some installs have.
            if (entry.is_directory() && numeric(name) && name != "0") {
                location.accounts.push_back(name);
            }
        }
        if (!location.accounts.empty()) {
            return location;
        }
    }
    return std::nullopt;
}

bool btech_steam::started_from_steam() {
    return std::getenv("SteamGameId") != nullptr || std::getenv("SteamAppId") != nullptr;
}

bool btech_steam::in_game_mode() {
#if defined(_WIN32)
    return false;
#else
    // Steam Deck Game Mode (or any gamescope session Steam runs as the shell).
    const char* desktop = std::getenv("XDG_CURRENT_DESKTOP");
    return std::getenv("GAMESCOPE_WAYLAND_DISPLAY") != nullptr ||
           (desktop != nullptr && std::strcmp(desktop, "gamescope") == 0);
#endif
}

bool btech_steam::steam_running() {
#if defined(_WIN32)
    DWORD pid = registry_dword(L"Software\\Valve\\Steam\\ActiveProcess", L"pid");
    if (pid == 0) {
        return false;
    }
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (process == nullptr) {
        return false;
    }
    DWORD code = 0;
    bool running = GetExitCodeProcess(process, &code) && code == STILL_ACTIVE;
    CloseHandle(process);
    return running;
#elif defined(__APPLE__)
    // No pid file on macOS; ask pgrep for Steam's main process.
    return std::system("pgrep -x steam_osx >/dev/null 2>&1") == 0;
#elif defined(__ANDROID__)
    return false;
#else
    const char* home = std::getenv("HOME");
    if (home == nullptr) {
        return false;
    }
    // Native Steam and Flatpak Steam keep their pid in different places. A
    // pid counts only while that process is still Steam (pids get reused).
    for (const char* rel : { ".steam/steam.pid", ".var/app/com.valvesoftware.Steam/.steam/steam.pid" }) {
        std::ifstream pid_file(fs::path(home) / rel);
        long pid = 0;
        if (!(pid_file >> pid) || pid <= 0 || kill((pid_t)pid, 0) != 0) {
            continue;
        }
        std::ifstream comm("/proc/" + std::to_string(pid) + "/comm");
        std::string name;
        if (!(comm >> name) || name.rfind("steam", 0) == 0) {
            return true;   // no /proc to ask, or it is Steam
        }
    }
    // Flatpak Steam's pid file holds its pid inside the sandbox, which means
    // nothing out here: look for Steam's main process ("steam") by name.
    std::error_code ec;
    for (fs::directory_iterator it("/proc", ec), end; !ec && it != end; it.increment(ec)) {
        const std::string pid = it->path().filename().string();
        if (!numeric(pid)) continue;
        std::ifstream comm(it->path() / "comm");
        std::string name;
        if (std::getline(comm, name) && name == "steam") {
            return true;
        }
    }
    return false;
#endif
}

bool btech_steam::close_steam_and_wait(int seconds) {
    SDL_OpenURL("steam://exit");
    for (int i = 0; i < seconds * 4; i++) {
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
        if (!steam_running()) {
            // Give it a moment to finish writing its files.
            std::this_thread::sleep_for(std::chrono::seconds(2));
            return true;
        }
    }
    return false;
}

void btech_steam::open_steam() {
    SDL_OpenURL("steam://open/games");
}

btech_steam::Result btech_steam::add_shortcut(const Location& where) {
    Result result;
    fs::path exe = this_exe();
    if (exe.empty()) {
        result.error = "Couldn't find this program's own file.";
        return result;
    }
    std::string exe_field = quoted(exe);
    // The program itself (a tar build's Exe is its run.sh): the icon, and
    // the Exe of entries an earlier version made.
    fs::path binary = exe;
#if !defined(_WIN32) && !defined(__APPLE__)
    if (exe.filename() == "run.sh") {
        std::error_code self_ec;
        fs::path self = fs::read_symlink("/proc/self/exe", self_ec);
        if (!self.empty()) binary = self;
    }
#endif
    std::string old_exe_field = quoted(binary);
    std::string start_dir = quoted(exe.parent_path());
    uint32_t app_id = crc32(exe_field + kAppName) | 0x80000000u;

    struct Picture {
        std::string suffix;   // after the app id
        std::vector<uint8_t> data;
    };
    std::vector<Picture> pictures;
    std::vector<Image> sources;
    // The player's own pictures next to the program win over the downloads:
    // steam_cover.png/.jpg and steam_banner.png/.jpg.
    const char* const local_names[] = { "steam_cover", "steam_banner" };
    for (size_t k = 0; k < sizeof kArtUrls / sizeof kArtUrls[0]; ++k) {
        const char* url = kArtUrls[k];
        std::vector<uint8_t> file;
        for (const char* ext : { ".png", ".jpg", ".jpeg" }) {
            std::ifstream in(exe.parent_path() / (std::string(local_names[k]) + ext), std::ios::binary);
            if (in) {
                file.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
                break;
            }
        }
        if (file.empty() && url[0] != '\0') file = download(url);
        int w = 0, h = 0, channels = 0;
        uint8_t* pixels = file.empty() ? nullptr : stbi_load_from_memory(file.data(), (int)file.size(), &w, &h, &channels, 3);
        if (pixels == nullptr) {
            sources.push_back({});
            continue;
        }
        sources.push_back({ w, h, std::vector<uint8_t>(pixels, pixels + (size_t)w * h * 3) });
        stbi_image_free(pixels);
    }
    for (const ArtPiece& piece : kArt) {
        const Image& source = sources[piece.source];
        if (source.rgb.empty()) {
            continue;
        }
        Image image = compose(source, piece.width, piece.height);
        Picture picture{ std::string(piece.suffix) + ".jpg", {} };
        if (stbi_write_jpg_to_func(append_bytes, &picture.data, image.width, image.height, 3, image.rgb.data(), 92)) {
            pictures.push_back(std::move(picture));
        }
    }

    std::string first_error;
    for (const std::string& account : where.accounts) {
        // One account's trouble doesn't stop the others.
        auto fail = [&](const std::string& text) {
            if (first_error.empty()) first_error = text;
        };
        fs::path config = where.root / "userdata" / account / "config";
        fs::path file = config / "shortcuts.vdf";
        std::error_code ec;
        fs::create_directories(config, ec);

        Node root;
        Node* shortcuts = nullptr;
        if (fs::exists(file, ec)) {
            bool read_ok = false;
            std::vector<uint8_t> data = read_file(file, &read_ok);
            size_t pos = 0;
            if (!read_ok || (!data.empty() && !read_map(data, pos, root))) {
                fail("Steam's shortcut list (" + utf8(file) + ") couldn't be read, so it was left alone.");
                continue;
            }
            // The player's own file, from before the first change: kept.
            fs::copy_file(file, config / "shortcuts.vdf.btech-backup", fs::copy_options::skip_existing, ec);
        }
        shortcuts = root.find("shortcuts");
        if (shortcuts == nullptr) {
            Node map;
            map.key = "shortcuts";
            root.children.push_back(std::move(map));
            shortcuts = &root.children.back();
        }

        // This copy's entry if it's there already (same program file).
        Node* entry = nullptr;
        for (Node& existing : shortcuts->children) {
            Node* exe_node = existing.find("Exe");
            if (exe_node == nullptr) {
                exe_node = existing.find("exe");
            }
            if (exe_node != nullptr && (exe_node->text == exe_field || exe_node->text == old_exe_field)) {
                entry = &existing;
                break;
            }
        }
        bool added = entry == nullptr;
        uint32_t entry_id = app_id;
        if (!added) {
            // Keep what the player set in Steam (launch options, collections,
            // last played, and the id their artwork and play time hang on);
            // refresh only what identifies this copy.
            if (Node* id = entry->find("appid")) {
                if (id->type == kInt32) {
                    entry_id = (uint32_t)id->raw[0] | (uint32_t)id->raw[1] << 8 |
                               (uint32_t)id->raw[2] << 16 | (uint32_t)id->raw[3] << 24;
                }
            }
            for (Node fresh : { int_node("appid", entry_id), string_node("AppName", kAppName),
                                string_node("Exe", exe_field), string_node("StartDir", start_dir),
                                string_node("icon", utf8(binary)) }) {
                Node* old = entry->find(fresh.key);
                if (old == nullptr) {
                    // Older Steam files spell some keys in lower case.
                    std::string lower = fresh.key;
                    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return (char)std::tolower(c); });
                    old = entry->find(lower);
                }
                if (old != nullptr) {
                    *old = fresh;
                } else {
                    entry->children.push_back(fresh);
                }
            }
        } else {
            // The next free index ("0", "1", ... may have gaps).
            long next = 0;
            for (const Node& existing : shortcuts->children) {
                if (numeric(existing.key)) {
                    next = std::max(next, std::strtol(existing.key.c_str(), nullptr, 10) + 1);
                }
            }
            Node map;
            map.key = std::to_string(next);
            shortcuts->children.push_back(std::move(map));
            entry = &shortcuts->children.back();
        }

        Node tags;
        tags.key = "tags";
        if (added) entry->children = {
            int_node("appid", app_id),
            string_node("AppName", kAppName),
            string_node("Exe", exe_field),
            string_node("StartDir", start_dir),
            string_node("icon", utf8(binary)),
            string_node("ShortcutPath", ""),
            string_node("LaunchOptions", ""),
            int_node("IsHidden", 0),
            int_node("AllowDesktopConfig", 1),
            int_node("AllowOverlay", 1),
            int_node("OpenVR", 0),
            int_node("Devkit", 0),
            string_node("DevkitGameID", ""),
            int_node("DevkitOverrideAppID", 0),
            int_node("LastPlayTime", 0),
            string_node("FlatpakAppID", ""),
            tags,
        };

        std::vector<uint8_t> out;
        write_map(out, root);
        fs::path temp = config / "shortcuts.vdf.btech-new";
        {
            std::ofstream stream(temp, std::ios::binary | std::ios::trunc);
            stream.write(reinterpret_cast<const char*>(out.data()), (std::streamsize)out.size());
            if (!stream) {
                fail("Couldn't write " + utf8(temp) + ".");
                continue;
            }
        }
        fs::rename(temp, file, ec);
        if (ec) {
            fail("Couldn't replace " + utf8(file) + ": " + ec.message());
            continue;
        }
        result.added = result.added || added;
        result.accounts++;

        fs::path grid = config / "grid";
        fs::create_directories(grid, ec);
        int saved = 0;
        for (const Picture& picture : pictures) {
            std::ofstream stream(grid / (std::to_string(entry_id) + picture.suffix), std::ios::binary | std::ios::trunc);
            stream.write(reinterpret_cast<const char*>(picture.data.data()), (std::streamsize)picture.data.size());
            if (stream) {
                saved++;
            }
        }
        result.art = std::max(result.art, saved);
    }
    result.ok = result.accounts > 0 || first_error.empty();
    result.error = first_error;
    return result;
}

// --- The job behind the menu row and --add-to-steam -------------------------

namespace {
    std::atomic<int> g_state{ BTECH_STEAM_IDLE };
    // Never destroyed: the worker may still report while the program exits.
    std::mutex& g_message_mutex = *new std::mutex;
    std::string& g_message = *new std::string;
    std::thread* g_worker = nullptr;

    // Quitting mid-job waits for it, so Steam is reopened and no picture or
    // shortcuts.vdf is left half-written.
    void join_worker() {
        if (g_worker != nullptr && g_worker->joinable()) {
            g_worker->join();
        }
    }

    void set_message(const std::string& text) {
        std::lock_guard<std::mutex> lock(g_message_mutex);
        g_message = text;
    }

    bool run_job() {
        std::optional<btech_steam::Location> where = btech_steam::locate();
        if (!where) {
            set_message("Steam isn't installed for this user.");
            return false;
        }
        bool was_running = btech_steam::steam_running();
        if (was_running && (btech_steam::in_game_mode() || btech_steam::started_from_steam())) {
            // Closing Steam here would end the Steam Deck's Game Mode session,
            // or the session this game was started from.
            set_message(btech_steam::in_game_mode()
                            ? "Switch to Desktop Mode to add the game to Steam."
                            : "Close the game, start it outside Steam, then add it.");
            return false;
        }
        if (was_running) {
            set_message("Closing Steam...");
            if (!btech_steam::close_steam_and_wait(20)) {
                set_message("Steam didn't close. Close it and try again.");
                return false;
            }
        }
        set_message("Adding to Steam...");
        btech_steam::Result result = btech_steam::add_shortcut(*where);
        if (!result.ok) {
            set_message(result.error.empty() ? "Couldn't add the game to Steam." : result.error);
        } else {
            char text[200];
            std::snprintf(text, sizeof text, "%s Steam (%d account%s, %d picture%s).",
                          result.added ? "Added to" : "Updated in", result.accounts,
                          result.accounts == 1 ? "" : "s", result.art, result.art == 1 ? "" : "s");
            set_message(result.error.empty() ? std::string(text) : std::string(text) + " " + result.error);
        }
        if (was_running) {
            btech_steam::open_steam();
        }
        return result.ok;
    }
}

extern "C" int btech_steam_start(void) {
    int expected = BTECH_STEAM_IDLE;
    if (!g_state.compare_exchange_strong(expected, BTECH_STEAM_WORKING)) {
        expected = BTECH_STEAM_DONE;
        if (!g_state.compare_exchange_strong(expected, BTECH_STEAM_WORKING)) {
            return 0;
        }
    }
    set_message("Starting...");
    static bool registered = false;
    if (!registered) {
        registered = true;
        std::atexit(join_worker);
    }
    join_worker();   // a finished earlier job
    delete g_worker;
    try {
        g_worker = new std::thread([] {
            try {
                run_job();
            } catch (const std::exception& e) {
                set_message(std::string("Couldn't add the game to Steam: ") + e.what());
            } catch (...) {
                set_message("Couldn't add the game to Steam.");
            }
            g_state = BTECH_STEAM_DONE;
        });
    } catch (...) {
        g_worker = nullptr;
        set_message("Couldn't start adding the game to Steam.");
        g_state = BTECH_STEAM_DONE;
        return 0;
    }
    return 1;
}

extern "C" int btech_steam_status(char* message, size_t size) {
    std::lock_guard<std::mutex> lock(g_message_mutex);
    if (message && size) {
        std::snprintf(message, size, "%s", g_message.c_str());
    }
    return g_state;
}

extern "C" int btech_steam_add_now(char* message, size_t size) {
    bool ok = run_job();
    btech_steam_status(message, size);
    return ok;
}
