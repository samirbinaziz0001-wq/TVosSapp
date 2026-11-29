#include "platform.hpp"
#include "browser_engine.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <netinet/in.h>
#include <set>
#include <signal.h>
#include <sstream>
#include <sys/socket.h>
#include <sys/statvfs.h>
#include <sys/types.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <unistd.h>

namespace fs = std::filesystem;

namespace tvos::platform {

namespace {

std::string trim(const std::string& s) {
    size_t a = 0;
    while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    size_t b = s.size();
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

std::string lowerStr(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string runCapture(const std::string& cmd, int* exitCode = nullptr) {
    std::string result;
    std::array<char, 4096> buf{};
    FILE* pipe = popen(cmd.c_str(), "r");
    if (!pipe) {
        if (exitCode) *exitCode = -1;
        return "";
    }
    while (fgets(buf.data(), static_cast<int>(buf.size()), pipe) != nullptr) {
        result += buf.data();
    }
    int status = pclose(pipe);
    if (exitCode) {
        *exitCode = WIFEXITED(status) ? WEXITSTATUS(status) : status;
    }
    return result;
}

std::string findFirstBinary(const std::vector<std::string>& candidates) {
    for (const auto& c : candidates) {
        std::string out = trim(runCapture("command -v " + c + " 2>/dev/null"));
        if (!out.empty()) return out;
    }
    return "";
}

std::string cleanDesktopExec(const std::string& raw) {
    std::string out;
    bool inQuote = false;
    for (size_t i = 0; i < raw.size(); ++i) {
        if (raw[i] == '"') {
            inQuote = !inQuote;
            out += raw[i];
            continue;
        }
        if (raw[i] == '%' && i + 1 < raw.size()) {
            char code = raw[i + 1];
            if (code == '%') {
                out += '%';
                ++i;
                continue;
            }
            if (std::string("fFuUdDnNickvm").find(code) != std::string::npos) {
                ++i;
                continue;
            }
        }
        out += raw[i];
    }
    return trim(out);
}

std::pair<Color, Color> paletteForName(const std::string& name) {
    static const std::vector<std::pair<Color, Color>> palettes = {
        {{45, 108, 223, 255}, {20, 56, 140, 255}},
        {{22, 163, 148, 255}, {12, 88, 92, 255}},
        {{139, 92, 246, 255}, {76, 29, 149, 255}},
        {{234, 88, 12, 255}, {154, 52, 18, 255}},
        {{219, 39, 119, 255}, {131, 24, 67, 255}},
        {{16, 185, 129, 255}, {6, 95, 70, 255}},
        {{71, 85, 105, 255}, {30, 41, 59, 255}},
        {{202, 138, 4, 255}, {113, 63, 18, 255}},
    };
    size_t h = 2166136261u;
    for (unsigned char c : name) {
        h ^= c;
        h *= 16777619u;
    }
    return palettes[h % palettes.size()];
}

std::string shellQuote(const std::string& s) {
    std::string out = "'";
    for (char c : s) {
        if (c == '\'') out += "'\\''";
        else out += c;
    }
    out += "'";
    return out;
}

} // namespace

std::string getHomeDir() {
    const char* home = std::getenv("HOME");
    return home ? std::string(home) : "/tmp";
}

std::string getConfigDir() {
    const char* xdg = std::getenv("XDG_CONFIG_HOME");
    if (xdg && *xdg) {
        return (fs::path(xdg) / "tvossapp").string();
    }
    return (fs::path(getHomeDir()) / ".config" / "tvossapp").string();
}

std::vector<AppEntry> discoverInstalledApps() {
    std::vector<AppEntry> result;
    std::set<std::string> seenNames;

    const std::vector<std::string> dirs = {
        getHomeDir() + "/.local/share/applications",
        "/usr/local/share/applications",
        "/usr/share/applications",
        "/var/lib/flatpak/exports/share/applications",
        getHomeDir() + "/.local/share/flatpak/exports/share/applications",
        "/var/lib/snapd/desktop/applications"
    };

    for (const auto& dir : dirs) {
        std::error_code ec;
        if (!fs::exists(dir, ec) || !fs::is_directory(dir, ec)) continue;

        for (const auto& entry : fs::directory_iterator(dir, ec)) {
            if (ec) break;
            if (!entry.is_regular_file(ec)) continue;
            if (entry.path().extension() != ".desktop") continue;

            std::ifstream in(entry.path());
            if (!in.is_open()) continue;

            bool inDesktopEntry = false;
            bool noDisplay = false;
            bool hidden = false;
            bool isTerminalApp = false;
            std::string type;
            std::string name;
            std::string execCmd;
            std::string categories;

            std::string line;
            while (std::getline(in, line)) {
                std::string t = trim(line);
                if (t.empty() || t[0] == '#') continue;
                if (t.front() == '[' && t.back() == ']') {
                    inDesktopEntry = (t == "[Desktop Entry]");
                    continue;
                }
                if (!inDesktopEntry) continue;

                auto eq = t.find('=');
                if (eq == std::string::npos) continue;
                std::string key = trim(t.substr(0, eq));
                std::string val = trim(t.substr(eq + 1));

                if (key == "Type") type = val;
                else if (key == "Name" && name.empty()) name = val;
                else if (key == "Exec" && execCmd.empty()) execCmd = val;
                else if (key == "Categories") categories = val;
                else if (key == "NoDisplay") noDisplay = (lowerStr(val) == "true");
                else if (key == "Hidden") hidden = (lowerStr(val) == "true");
                else if (key == "Terminal") isTerminalApp = (lowerStr(val) == "true");
            }

            if (type != "Application" || noDisplay || hidden) continue;
            if (name.empty() || execCmd.empty()) continue;

            std::string lname = lowerStr(name);
            if (lname == "tv os" || lname == "tvossapp") continue;
            if (seenNames.count(lname)) continue;

            std::string cleaned = cleanDesktopExec(execCmd);
            if (cleaned.empty()) continue;

            if (isTerminalApp) {
                std::string termBin = findFirstBinary({"x-terminal-emulator", "xfce4-terminal", "gnome-terminal", "konsole", "xterm"});
                if (!termBin.empty()) {
                    cleaned = termBin + " -e " + cleaned;
                }
            }

            seenNames.insert(lname);
            AppEntry app;
            app.id = "deb_" + entry.path().stem().string();
            app.name = name;
            app.command = cleaned;
            app.category = categories.empty() ? "Linux App" : categories;
            app.badge = name.substr(0, std::min<size_t>(2, name.size()));
            app.kind = AppKind::NativeOS;
            app.fromDesktopFile = true;
            auto pal = paletteForName(name);
            app.bgTop = pal.first;
            app.bgBottom = pal.second;
            result.push_back(std::move(app));
        }
    }

    std::sort(result.begin(), result.end(), [](const AppEntry& a, const AppEntry& b) {
        return lowerStr(a.name) < lowerStr(b.name);
    });
    return result;
}

std::vector<WallpaperEntry> discoverLocalWallpapers() {
    std::vector<WallpaperEntry> list;
    const std::vector<std::string> dirs = {
        getHomeDir() + "/Pictures",
        getHomeDir() + "/Pictures/Wallpapers",
        "/usr/share/backgrounds",
        "/usr/share/wallpapers"
    };
    const std::set<std::string> exts = {".jpg", ".jpeg", ".png", ".bmp", ".webp"};

    for (const auto& dir : dirs) {
        std::error_code ec;
        if (!fs::exists(dir, ec) || !fs::is_directory(dir, ec)) continue;
        for (const auto& entry : fs::recursive_directory_iterator(dir, fs::directory_options::skip_permission_denied, ec)) {
            if (ec) break;
            if (!entry.is_regular_file(ec)) continue;
            std::string ext = lowerStr(entry.path().extension().string());
            if (!exts.count(ext)) continue;

            WallpaperEntry wp;
            wp.id = "file:" + entry.path().string();
            wp.name = entry.path().stem().string();
            wp.path = entry.path().string();
            wp.isProcedural = false;
            list.push_back(std::move(wp));
            if (list.size() >= 48) return list;
        }
    }
    return list;
}

bool launchCommandDetached(const std::string& command, std::string& outError) {
    if (command.empty()) {
        outError = "Empty launch command";
        return false;
    }

    pid_t pid = fork();
    if (pid < 0) {
        outError = "fork() failed";
        return false;
    }
    if (pid == 0) {
        setsid();
        pid_t pid2 = fork();
        if (pid2 == 0) {
            execl("/bin/sh", "sh", "-c", command.c_str(), nullptr);
            _exit(127);
        }
        _exit(0);
    }
    int status = 0;
    waitpid(pid, &status, 0);
    return true;
}

namespace {

bool launchChromiumLite(const std::string& bin,
                        const std::string& url,
                        const std::string& profileDir,
                        const std::string& extDir,
                        bool appKioskMode,
                        const std::string& customUa,
                        std::string& outError) {
    std::string cmd = shellQuote(bin);
    if (appKioskMode) {
        cmd += " --kiosk --app=" + shellQuote(url);
    } else {
        cmd += " --start-fullscreen " + shellQuote(url);
    }
    cmd += " --start-fullscreen --no-first-run --no-default-browser-check"
           " --disable-infobars --hide-crash-restore-bubble"
           " --autoplay-policy=no-user-gesture-required"
           " --restore-last-session"
           " --user-data-dir=" + shellQuote(profileDir);
    if (!extDir.empty()) {
        cmd += " --load-extension=" + shellQuote(extDir);
    }
    if (!customUa.empty()) {
        cmd += " --disable-features=UserAgentClientHint"
               " --user-agent=" + shellQuote(customUa);
    }
    return launchCommandDetached(cmd, outError);
}

bool isChromiumDesktopCommand(const std::string& cmd) {
    if (cmd.find(';') != std::string::npos || cmd.find('|') != std::string::npos ||
        cmd.find('&') != std::string::npos) {
        return false;
    }
    std::string lc = lowerStr(trim(cmd));
    static const char* kChromiumBins[] = {
        "chromium", "chromium-browser", "google-chrome", "brave-browser", "microsoft-edge", "vivaldi"
    };
    for (const char* b : kChromiumBins) {
        if (lc.find(b) != std::string::npos) return true;
    }
    return false;
}

void closeYouTubeBrowserSession() {
    std::error_code ec;
    std::vector<pid_t> targets;
    const pid_t self = getpid();
    for (const auto& entry : fs::directory_iterator("/proc", ec)) {
        if (ec) break;
        std::string name = entry.path().filename().string();
        if (name.empty() || !std::all_of(name.begin(), name.end(), [](unsigned char c) { return std::isdigit(c) != 0; })) {
            continue;
        }
        pid_t pid = static_cast<pid_t>(std::strtol(name.c_str(), nullptr, 10));
        if (pid <= 1 || pid == self) continue;

        std::ifstream cmdIn(entry.path() / "cmdline", std::ios::binary);
        if (!cmdIn.is_open()) continue;
        std::string raw((std::istreambuf_iterator<char>(cmdIn)), std::istreambuf_iterator<char>());
        for (char& ch : raw) {
            if (ch == '\0') ch = ' ';
        }
        if (raw.find("browser_engine_lite/yt_tv_profile") != std::string::npos ||
            raw.find("browser_engine_lite/ff_yt_profile") != std::string::npos) {
            targets.push_back(pid);
        }
    }

    for (pid_t pid : targets) {
        kill(pid, SIGTERM);
    }
    if (!targets.empty()) {
        usleep(120000);
        for (pid_t pid : targets) {
            std::string procPath = "/proc/" + std::to_string(pid);
            if (fs::exists(procPath, ec)) {
                kill(pid, SIGKILL);
            }
        }
    }
}

} // namespace

bool pollBrowserCloseBridge() {
    static int listenFd = -1;
    static bool bindFailed = false;
    if (bindFailed) return false;

    if (listenFd < 0) {
        listenFd = socket(AF_INET, SOCK_STREAM, 0);
        if (listenFd < 0) {
            bindFailed = true;
            return false;
        }
        int yes = 1;
        setsockopt(listenFd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
        int flags = fcntl(listenFd, F_GETFL, 0);
        if (flags >= 0) {
            fcntl(listenFd, F_SETFL, flags | O_NONBLOCK);
        }

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        addr.sin_port = htons(browser::YT_CLOSE_BRIDGE_PORT);
        if (bind(listenFd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0 ||
            listen(listenFd, 8) != 0) {
            close(listenFd);
            listenFd = -1;
            bindFailed = true;
            return false;
        }
    }

    bool closeRequested = false;
    for (int i = 0; i < 4; ++i) {
        int clientFd = accept(listenFd, nullptr, nullptr);
        if (clientFd < 0) break;

        char buf[512]{};
        ssize_t n = recv(clientFd, buf, sizeof(buf) - 1, MSG_DONTWAIT);
        if (n > 0) {
            std::string req(buf, static_cast<size_t>(n));
            if (req.find("/close-yt") != std::string::npos) {
                closeRequested = true;
            }
        }
        const char* resp =
            "HTTP/1.1 204 No Content\r\n"
            "Access-Control-Allow-Origin: *\r\n"
            "Connection: close\r\n\r\n";
        (void)send(clientFd, resp, std::strlen(resp), MSG_NOSIGNAL);
        close(clientFd);
    }

    if (closeRequested) {
        closeYouTubeBrowserSession();
        return true;
    }
    return false;
}

bool launchWebKiosk(const std::string& url, std::string& outError) {
    if (browser::isYouTubeTvUrl(url)) {
        return launchYouTubeTV(outError);
    }
    auto eng = browser::preparePersistentEngine(getConfigDir());
    std::string chromium = findFirstBinary({
        "chromium", "chromium-browser", "google-chrome", "brave-browser", "microsoft-edge", "vivaldi"
    });
    if (!chromium.empty()) {
        return launchChromiumLite(chromium, url, eng.defaultProfileDir, eng.uaExtensionDir,
                                  true, browser::LINUX_OS_DEFAULT_USER_AGENT, outError);
    }

    std::string firefox = findFirstBinary({"firefox-esr", "firefox"});
    if (!firefox.empty()) {
        std::string cmd = shellQuote(firefox) +
            " --kiosk --profile " + shellQuote(eng.firefoxProfileDir) + " " + shellQuote(url);
        return launchCommandDetached(cmd, outError);
    }

    outError = "No browser found. Install Chromium from Store for Browser Engine Lite.";
    return false;
}

bool launchYouTubeTV(std::string& outError) {
    auto eng = browser::preparePersistentEngine(getConfigDir());
    std::string chromium = findFirstBinary({
        "chromium", "chromium-browser", "google-chrome", "brave-browser", "microsoft-edge", "vivaldi"
    });
    if (!chromium.empty()) {
        return launchChromiumLite(chromium, browser::YOUTUBE_TV_URL, eng.youtubeProfileDir,
                                  eng.uaExtensionDir, true, browser::LINUX_OS_DEFAULT_USER_AGENT, outError);
    }

    std::string firefox = findFirstBinary({"firefox-esr", "firefox"});
    if (!firefox.empty()) {
        std::string cmd = shellQuote(firefox) +
            " --kiosk --profile " + shellQuote(eng.firefoxYoutubeProfileDir) +
            " " + shellQuote(browser::YOUTUBE_TV_URL);
        return launchCommandDetached(cmd, outError);
    }

    outError = "Install Chromium in Store to run YouTube TV in Browser Engine Lite.";
    return false;
}

bool launchApp(const AppEntry& app, std::string& outError) {
    if (app.kind == AppKind::YouTubeTV || browser::isYouTubeTvUrl(app.command)) {
        return launchYouTubeTV(outError);
    }
    if (app.kind == AppKind::Browser) {
        auto eng = browser::preparePersistentEngine(getConfigDir());
        std::string url = app.command.empty() ? "https://www.google.com" : app.command;
        std::string chromium = findFirstBinary({
            "chromium", "chromium-browser", "google-chrome", "brave-browser", "microsoft-edge", "vivaldi"
        });
        if (!chromium.empty()) {
            return launchChromiumLite(chromium, url, eng.defaultProfileDir, eng.uaExtensionDir,
                                      false, browser::LINUX_OS_DEFAULT_USER_AGENT, outError);
        }
        std::string firefox = findFirstBinary({"firefox-esr", "firefox"});
        if (!firefox.empty()) {
            std::string cmd = shellQuote(firefox) +
                " --profile " + shellQuote(eng.firefoxProfileDir) + " " + shellQuote(url);
            return launchCommandDetached(cmd, outError);
        }
        return launchCommandDetached(url, outError);
    }
    if (app.kind == AppKind::Netflix || app.kind == AppKind::PrimeVideo ||
        app.kind == AppKind::JioHotstar || app.kind == AppKind::AppleTV ||
        app.kind == AppKind::Music || app.kind == AppKind::WebKiosk ||
        browser::isWebUrl(app.command)) {
        return launchWebKiosk(app.command, outError);
    }
    if (app.kind == AppKind::NativeOS && isChromiumDesktopCommand(app.command)) {
        auto eng = browser::preparePersistentEngine(getConfigDir());
        std::string cmd = app.command +
            " --disable-features=UserAgentClientHint"
            " --user-agent=" + shellQuote(browser::LINUX_OS_DEFAULT_USER_AGENT) +
            " --load-extension=" + shellQuote(eng.uaExtensionDir);
        return launchCommandDetached(cmd, outError);
    }
    return launchCommandDetached(app.command, outError);
}

SystemMetrics querySystemMetrics() {
    SystemMetrics m;

    // OS Release
    std::ifstream osr("/etc/os-release");
    std::string line;
    while (std::getline(osr, line)) {
        if (line.rfind("PRETTY_NAME=", 0) == 0) {
            std::string v = line.substr(12);
            if (v.size() >= 2 && v.front() == '"' && v.back() == '"') {
                v = v.substr(1, v.size() - 2);
            }
            m.osName = v;
            break;
        }
    }
    if (m.osName.empty()) m.osName = "Debian GNU/Linux 13 (trixie)";

    char host[256]{};
    if (gethostname(host, sizeof(host)) == 0) {
        m.hostname = host;
    } else {
        m.hostname = "debian-tv";
    }

    struct utsname uts{};
    if (uname(&uts) == 0) {
        m.arch = uts.machine;
    } else {
        m.arch = "x86_64";
    }

    struct statvfs vfs{};
    if (statvfs("/", &vfs) == 0) {
        m.diskTotalBytes = static_cast<uint64_t>(vfs.f_blocks) * vfs.f_frsize;
        m.diskFreeBytes = static_cast<uint64_t>(vfs.f_bavail) * vfs.f_frsize;
        m.diskUsedBytes = m.diskTotalBytes > m.diskFreeBytes ? (m.diskTotalBytes - m.diskFreeBytes) : 0;
    }

    // RAM from /proc/meminfo
    std::ifstream mem("/proc/meminfo");
    uint64_t memTotalKB = 0, memAvailKB = 0;
    while (std::getline(mem, line)) {
        if (line.rfind("MemTotal:", 0) == 0) {
            std::istringstream iss(line.substr(9));
            iss >> memTotalKB;
        } else if (line.rfind("MemAvailable:", 0) == 0) {
            std::istringstream iss(line.substr(13));
            iss >> memAvailKB;
        }
    }
    m.ramTotalMB = memTotalKB / 1024;
    m.ramUsedMB = (memTotalKB > memAvailKB) ? ((memTotalKB - memAvailKB) / 1024) : 0;

    std::string ips = trim(runCapture("hostname -I 2>/dev/null"));
    if (!ips.empty()) {
        std::istringstream iss(ips);
        iss >> m.ipAddress;
    }
    if (m.ipAddress.empty()) m.ipAddress = "127.0.0.1";

    std::string ssid = trim(runCapture("iwgetid -r 2>/dev/null"));
    if (ssid.empty()) {
        std::string nm = trim(runCapture("nmcli -t -f ACTIVE,SSID dev wifi 2>/dev/null | grep '^yes:' | head -n1 | cut -d: -f2-"));
        ssid = nm;
    }
    m.wifiSsid = ssid.empty() ? "Wired / Ethernet" : ssid;
    m.wifiConnected = !ssid.empty();

    return m;
}

void setSystemVolume(int percent) {
    int p = std::clamp(percent, 0, 100);
    std::string unused;
    std::string cmd = "(pactl set-sink-volume @DEFAULT_SINK@ " + std::to_string(p) +
        "% || amixer -q sset Master " + std::to_string(p) + "%) >/dev/null 2>&1";
    launchCommandDetached(cmd, unused);
}

std::vector<std::pair<std::string, std::string>> scanWifiNetworks() {
    std::vector<std::pair<std::string, std::string>> nets;
    std::string out = runCapture("nmcli -t -f SSID,SECURITY,SIGNAL dev wifi list 2>/dev/null | head -n 12");
    std::istringstream iss(out);
    std::string line;
    std::set<std::string> seen;
    while (std::getline(iss, line)) {
        if (line.empty()) continue;
        std::vector<std::string> parts;
        std::stringstream ss(line);
        std::string item;
        while (std::getline(ss, item, ':')) parts.push_back(item);
        if (parts.empty() || parts[0].empty()) continue;
        if (seen.count(parts[0])) continue;
        seen.insert(parts[0]);
        std::string sec = parts.size() > 1 && !parts[1].empty() ? parts[1] : "Open";
        std::string sig = parts.size() > 2 ? parts[2] + "%" : "Good";
        nets.emplace_back(parts[0], sec + " · " + sig);
    }
    return nets;
}

bool isPackageInstalled(const std::string& packageId) {
    int rc = 1;
    std::string out = runCapture("dpkg-query -W -f='${Status}' " + shellQuote(packageId) + " 2>/dev/null", &rc);
    return rc == 0 && out.find("install ok installed") != std::string::npos;
}

std::vector<StorePackage> getCuratedStoreCatalog() {
    std::vector<StorePackage> list = {
        {"vlc", "VLC Media Player", "Play movies, streams & IPTV", "Media", "vlc", "VL"},
        {"kodi", "Kodi TV Center", "Full-screen home theater hub", "Media", "kodi", "KD"},
        {"mpv", "MPV Player", "Lightweight hardware video player", "Media", "mpv", "MP"},
        {"chromium", "Chromium Browser", "Required for YouTube TV bezel-free mode", "Internet", "chromium", "CR"},
        {"firefox-esr", "Firefox ESR", "Debian Extended Support browser", "Internet", "firefox-esr", "FX"},
        {"rhythmbox", "Rhythmbox Music", "Music library & radio player", "Audio", "rhythmbox", "RB"},
        {"audacious", "Audacious Audio", "Crisp low-latency audio player", "Audio", "audacious", "AU"},
        {"obs-studio", "OBS Studio", "Screen capture & streaming studio", "Media", "obs", "OB"},
        {"gimp", "GIMP Editor", "Image & wallpaper editing suite", "Graphics", "gimp", "GM"},
        {"libreoffice", "LibreOffice", "Documents, sheets & presentations", "Office", "libreoffice", "LO"},
        {"transmission-gtk", "Transmission", "Lightweight torrent downloader", "Internet", "transmission-gtk", "TR"},
        {"gparted", "GParted", "Disk & USB drive manager", "System", "gparted", "GP"},
        {"htop", "htop Monitor", "Interactive Linux process viewer", "System", "htop", "HT"},
        {"fastfetch", "Fastfetch", "System hardware summary tool", "System", "fastfetch", "FF"},
        {"gnome-software", "GNOME Software", "Full graphical Debian app store", "Store", "gnome-software", "GS"},
        {"thunar", "Thunar Files", "Fast Debian file manager", "System", "thunar", "TH"}
    };
    for (auto& pkg : list) {
        pkg.installed = isPackageInstalled(pkg.id);
    }
    return list;
}

std::vector<StorePackage> searchStorePackages(const std::string& query) {
    std::string q = trim(query);
    if (q.empty()) return getCuratedStoreCatalog();

    std::vector<StorePackage> results;
    std::string out = runCapture("apt-cache search --names-only " + shellQuote(q) + " 2>/dev/null | head -n 24");
    if (out.empty()) {
        out = runCapture("apt-cache search " + shellQuote(q) + " 2>/dev/null | head -n 24");
    }

    std::istringstream iss(out);
    std::string line;
    while (std::getline(iss, line)) {
        auto sep = line.find(" - ");
        if (sep == std::string::npos) continue;
        std::string pkgId = trim(line.substr(0, sep));
        std::string desc = trim(line.substr(sep + 3));
        if (pkgId.empty()) continue;

        StorePackage sp;
        sp.id = pkgId;
        sp.name = pkgId;
        sp.summary = desc;
        sp.category = "Debian APT";
        sp.launchCmd = pkgId;
        sp.badge = pkgId.substr(0, std::min<size_t>(2, pkgId.size()));
        for (char& c : sp.badge) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        sp.installed = isPackageInstalled(pkgId);
        results.push_back(std::move(sp));
    }
    return results;
}

bool installStorePackage(const std::string& packageId, std::string& outLog) {
    int rc = 1;
    std::string quoted = shellQuote(packageId);
    std::string cmd;
    if (geteuid() == 0) {
        cmd = "DEBIAN_FRONTEND=noninteractive apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y " + quoted + " 2>&1";
    } else if (!findFirstBinary({"pkexec"}).empty()) {
        cmd = "pkexec sh -c 'DEBIAN_FRONTEND=noninteractive apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y " + packageId + "' 2>&1";
    } else {
        cmd = "sudo -n sh -c 'DEBIAN_FRONTEND=noninteractive apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y " + packageId + "' 2>&1";
    }

    outLog = runCapture(cmd, &rc);
    return rc == 0;
}

std::string runShellCommand(const std::string& cmd, const std::string& cwd, std::string& outNewCwd) {
    outNewCwd = cwd;
    std::string t = trim(cmd);
    if (t.rfind("cd ", 0) == 0 || t == "cd") {
        std::string target = t.size() > 3 ? trim(t.substr(3)) : getHomeDir();
        if (target == "~") target = getHomeDir();
        fs::path next = fs::path(target).is_absolute() ? fs::path(target) : fs::path(cwd) / target;
        std::error_code ec;
        fs::path canon = fs::canonical(next, ec);
        if (!ec && fs::is_directory(canon, ec)) {
            outNewCwd = canon.string();
            return "";
        }
        return "cd: no such directory: " + target + "\n";
    }

    std::string full = "cd " + shellQuote(cwd) + " && " + cmd + " 2>&1";
    return runCapture(full);
}

} // namespace tvos::platform
