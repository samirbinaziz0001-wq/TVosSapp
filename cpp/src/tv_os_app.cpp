#include "tv_os_app.hpp"
#include "config.hpp"
#include "platform.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <sstream>

namespace fs = std::filesystem;

namespace tvos {

namespace {

std::string upperCopy(std::string s) {
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

std::string trimCopy(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

std::string formatClockParts(const std::string& fmt, std::string& outAmPm, std::string& outDate, std::string& outGreeting) {
    std::time_t now = std::time(nullptr);
    std::tm tmBuf{};
#ifdef _WIN32
    localtime_s(&tmBuf, &now);
#else
    localtime_r(&now, &tmBuf);
#endif
    char timeBuf[32]{};
    if (fmt == "24-hour") {
        std::snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d", tmBuf.tm_hour, tmBuf.tm_min);
        outAmPm = "";
    } else {
        int h12 = tmBuf.tm_hour % 12;
        if (h12 == 0) h12 = 12;
        std::snprintf(timeBuf, sizeof(timeBuf), "%d:%02d", h12, tmBuf.tm_min);
        outAmPm = (tmBuf.tm_hour >= 12) ? "PM" : "AM";
    }

    if (tmBuf.tm_hour < 5) outGreeting = "GOOD NIGHT";
    else if (tmBuf.tm_hour < 12) outGreeting = "GOOD MORNING";
    else if (tmBuf.tm_hour < 17) outGreeting = "GOOD AFTERNOON";
    else outGreeting = "GOOD EVENING";

    char dateBuf[64]{};
    std::strftime(dateBuf, sizeof(dateBuf), "%A, %d %B", &tmBuf);
    outDate = upperCopy(dateBuf);
    return timeBuf;
}

std::string formatBytes(uint64_t bytes) {
    const double gb = static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0);
    if (gb >= 1.0) {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%.1f GB", gb);
        return buf;
    }
    const double mb = static_cast<double>(bytes) / (1024.0 * 1024.0);
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.0f MB", mb);
    return buf;
}

std::vector<std::string> splitShellArgs(const std::string& input) {
    std::vector<std::string> out;
    std::string cur;
    bool inQuote = false;
    char quoteChar = '"';
    for (size_t i = 0; i < input.size(); ++i) {
        char c = input[i];
        if (inQuote) {
            if (c == quoteChar) inQuote = false;
            else cur.push_back(c);
        } else {
            if (c == '"' || c == '\'') {
                inQuote = true;
                quoteChar = c;
            } else if (c == ' ' || c == '\t') {
                if (!cur.empty()) {
                    out.push_back(cur);
                    cur.clear();
                }
            } else {
                cur.push_back(c);
            }
        }
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

bool isImagePath(const std::string& path) {
    auto dot = path.find_last_of('.');
    if (dot == std::string::npos) return false;
    std::string ext = path.substr(dot);
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp" || ext == ".webp";
}

std::vector<StorePackage> defaultHtmlStorePackages() {
    return {
        {"spotify", "Spotify", "Free · 24 MB", "Music", "https://open.spotify.com", "SP", SettingIcon::Sound, false, false},
        {"disneyplus", "Disney+", "Free · 24 MB", "Streaming", "https://www.disneyplus.com", "D+", SettingIcon::Display, false, false},
        {"twitch", "Twitch", "Free · 24 MB", "Streaming", "https://www.twitch.tv", "TW", SettingIcon::Gamepad, false, false},
        {"plex", "Plex", "Free · 24 MB", "Media", "https://app.plex.tv", "PX", SettingIcon::Display, false, false},
        {"vlc", "VLC", "Free · 24 MB", "Media", "vlc", "VL", SettingIcon::Picture, false, false},
        {"kodi", "Kodi", "Free · 24 MB", "Media", "kodi", "KD", SettingIcon::Apps, false, false},
        {"weather", "Weather", "Free · 24 MB", "Utility", "https://weather.com", "WT", SettingIcon::Display, false, false},
        {"calendar", "Calendar", "Free · 24 MB", "Utility", "https://calendar.google.com", "CL", SettingIcon::System, false, false},
        {"photos", "Photos", "Free · 24 MB", "Media", "internal_files", "PH", SettingIcon::Wallpaper, false, false},
        {"gameshub", "Games Hub", "Free · 24 MB", "Gaming", "steam", "GH", SettingIcon::Gamepad, false, false},
        {"fitness", "Fitness", "Free · 24 MB", "Health", "https://youtube.com/tv", "FT", SettingIcon::Accessibility, false, false},
        {"news", "News", "Free · 24 MB", "News", "https://news.google.com", "NW", SettingIcon::About, false, false}
    };
}

} // namespace

TVOSApp::TVOSApp(Renderer& renderer) : ren_(renderer) {
    config::loadSettings(state_);

    settingsCategories_ = {
        {"Network",       SettingIcon::Network},
        {"Display",       SettingIcon::Display},
        {"Wallpaper",     SettingIcon::Wallpaper},
        {"Picture",       SettingIcon::Picture},
        {"Sound",         SettingIcon::Sound},
        {"Apps",          SettingIcon::Apps},
        {"Storage",       SettingIcon::Storage},
        {"Accessibility", SettingIcon::Accessibility},
        {"Privacy",       SettingIcon::Privacy},
        {"System",        SettingIcon::System},
        {"About",         SettingIcon::About}
    };

    termCwd_ = platform::getHomeDir();
    filesCwd_ = platform::getHomeDir();

    appendTerminalLine("TV OS 4.2.1 Terminal. Type help to see commands.");
    appendTerminalLine("OS Integration: run `addapp \"Name\" \"cmd\"`, `install <pkg>`, or any Linux/Windows command.");

    rebuildWallpapers();
    applyCurrentWallpaper();
    rebuildApps();
    refreshMetrics();
    refreshStoreResults();
    buildSettingsRows();
    loadDirectory(filesCwd_);

    lastCustomAppsMTime_ = config::getCustomAppsMTime();
}

float TVOSApp::textZoom() const {
    if (state_.textSize == "Small") return 0.88f;
    if (state_.textSize == "Large") return 1.2f;
    if (state_.textSize == "Extra large") return 1.4f;
    return 1.0f;
}

Color TVOSApp::accentColor() const {
    if (state_.accent == "Teal" || state_.accent == "Emerald") return {53, 224, 192, 255};
    if (state_.accent == "Rose") return {255, 107, 157, 255};
    if (state_.accent == "Amber") return {255, 184, 77, 255};
    if (state_.accent == "Violet") return {184, 140, 255, 255};
    return {124, 140, 255, 255}; // Indigo default
}

void TVOSApp::rebuildWallpapers() {
    wallpapers_.clear();

    WallpaperEntry orig;
    orig.id = "original_tvos";
    orig.name = "Original TV OS (Matchday Showdown)";
    orig.isEmbeddedOriginal = true;
    orig.isProcedural = false;
    wallpapers_.push_back(orig);

    wallpapers_.push_back({"emerald_aurora", "Emerald Aurora", "", false, true, {11, 26, 18, 255}, {59, 76, 255, 255}, {22, 199, 176, 255}});
    wallpapers_.push_back({"midnight_indigo", "Midnight Indigo", "", false, true, {6, 8, 19, 255}, {92, 108, 255, 255}, {177, 60, 255, 255}});
    wallpapers_.push_back({"crimson_nebula", "Crimson Nebula", "", false, true, {20, 8, 16, 255}, {229, 45, 86, 255}, {118, 56, 232, 255}});

    auto localWps = platform::discoverLocalWallpapers();
    for (auto& lw : localWps) {
        wallpapers_.push_back(std::move(lw));
    }

    if (!state_.customWallpaperPath.empty() && fs::exists(state_.customWallpaperPath)) {
        WallpaperEntry custom;
        custom.id = "custom_path";
        custom.name = "Custom: " + fs::path(state_.customWallpaperPath).filename().string();
        custom.path = state_.customWallpaperPath;
        custom.isProcedural = false;
        wallpapers_.push_back(custom);
    }
}

void TVOSApp::applyCurrentWallpaper() {
    if (state_.wallpaperId == "original_tvos" || state_.wallpaperId.empty()) {
        if (ren_.setEmbeddedOriginalWallpaper()) return;
    }
    if (state_.wallpaperId == "custom_path" && !state_.customWallpaperPath.empty()) {
        if (ren_.setImageWallpaper(state_.customWallpaperPath)) return;
    }
    for (const auto& wp : wallpapers_) {
        if (wp.id == state_.wallpaperId || wp.path == state_.wallpaperId) {
            if (wp.isEmbeddedOriginal) {
                if (ren_.setEmbeddedOriginalWallpaper()) return;
            } else if (wp.isProcedural) {
                ren_.setProceduralWallpaper(wp);
                return;
            } else {
                if (ren_.setImageWallpaper(wp.path)) return;
            }
        }
    }
    ren_.setEmbeddedOriginalWallpaper();
}

void TVOSApp::rebuildApps() {
    apps_.clear();

    // Exact 10 core apps in HTML order:
    // ['YouTube','Netflix','Prime Video','JioHotstar','Apple TV','Store','Terminal','Browser','Files','Music']
    apps_.push_back({"builtin_youtube_tv", "YouTube", "https://youtube.com/tv", "Media", "TV",
                     AppKind::YouTubeTV, {255, 255, 255, 255}, {255, 255, 255, 255}, {15, 15, 15, 255}, true, false, false});
    apps_.push_back({"builtin_netflix", "Netflix", "https://www.netflix.com", "Streaming", "NF",
                     AppKind::Netflix, {255, 255, 255, 255}, {255, 255, 255, 255}, {229, 9, 20, 255}, true, false, false});
    apps_.push_back({"builtin_prime", "Prime Video", "https://www.primevideo.com", "Streaming", "PV",
                     AppKind::PrimeVideo, {26, 140, 255, 255}, {10, 104, 240, 255}, {255, 255, 255, 255}, true, false, false});
    apps_.push_back({"builtin_jiohotstar", "JioHotstar", "https://www.hotstar.com", "Streaming", "JH",
                     AppKind::JioHotstar, {0, 180, 255, 255}, {255, 10, 120, 255}, {255, 255, 255, 255}, true, false, false});
    apps_.push_back({"builtin_appletv", "Apple TV", "https://tv.apple.com", "Streaming", "TV",
                     AppKind::AppleTV, {42, 42, 44, 255}, {20, 20, 22, 255}, {255, 255, 255, 255}, true, false, false});
    apps_.push_back({"builtin_store", "Store", "internal_store", "Store", "ST",
                     AppKind::Store, {47, 123, 255, 255}, {20, 200, 216, 255}, {255, 255, 255, 255}, true, false, false});
    apps_.push_back({"builtin_terminal", "Terminal", "internal_terminal", "System", "SH",
                     AppKind::Terminal, {11, 14, 19, 255}, {11, 14, 19, 255}, {76, 255, 154, 255}, true, false, false});
    apps_.push_back({"builtin_browser", "Browser", "https://www.google.com", "Internet", "WEB",
                     AppKind::Browser, {123, 92, 255, 255}, {208, 76, 255, 255}, {255, 255, 255, 255}, true, false, false});
    apps_.push_back({"builtin_files", "Files", "internal_files", "System", "DIR",
                     AppKind::Files, {255, 176, 32, 255}, {255, 122, 24, 255}, {255, 255, 255, 255}, true, false, false});
    apps_.push_back({"builtin_music", "Music", "https://music.youtube.com", "Audio", "MU",
                     AppKind::Music, {255, 77, 109, 255}, {201, 24, 74, 255}, {255, 255, 255, 255}, true, false, false});

    // Terminal-added / Store-installed custom apps (.gn)
    auto customApps = config::loadCustomApps();
    for (auto& ca : customApps) {
        ca.bgTop = {58, 74, 102, 255};
        ca.bgBottom = {29, 38, 56, 255};
        apps_.push_back(std::move(ca));
    }

    // All Debian 13 .desktop / Windows Start Menu OS apps (.gn)
    if (state_.showAllSystemApps) {
        auto hidden = config::loadHiddenAppIds();
        auto osApps = platform::discoverInstalledApps();
        for (auto& oa : osApps) {
            if (std::find(hidden.begin(), hidden.end(), oa.id) != hidden.end()) continue;
            bool dup = false;
            for (const auto& ex : apps_) {
                if (ex.id == oa.id || ex.name == oa.name) { dup = true; break; }
            }
            if (!dup) {
                oa.bgTop = {58, 74, 102, 255};
                oa.bgBottom = {29, 38, 56, 255};
                apps_.push_back(std::move(oa));
            }
        }
    }

    if (dockIndex_ >= static_cast<int>(apps_.size())) {
        dockIndex_ = std::max(0, static_cast<int>(apps_.size()) - 1);
    }
}

void TVOSApp::refreshMetrics() {
    metrics_ = platform::querySystemMetrics();
}

void TVOSApp::refreshStoreResults() {
    std::string q = trimCopy(storeSearchQuery_);
    auto base = defaultHtmlStorePackages();
    auto customApps = config::loadCustomApps();

    auto isPinned = [&](const std::string& name, const std::string& pkgId) {
        for (const auto& ca : customApps) {
            if (ca.name == name || ca.command == pkgId) return true;
        }
        return false;
    };

    for (auto& sp : base) {
        bool osInst = (sp.id == "vlc" || sp.id == "kodi") ? platform::isPackageInstalled(sp.id) : false;
        sp.installed = osInst || isPinned(sp.name, sp.id);
        if (sp.installed) sp.summary = "On your home screen";
    }

    auto osStore = q.empty() ? platform::getCuratedStoreCatalog() : platform::searchStorePackages(q);
    for (auto& sp : osStore) {
        bool dup = false;
        for (const auto& b : base) {
            if (b.id == sp.id || b.name == sp.name) { dup = true; break; }
        }
        if (!dup) {
            sp.icon = SettingIcon::Apps;
            if (sp.installed) sp.summary = "On your home screen";
            else sp.summary = "OS Package · " + sp.id;
            base.push_back(std::move(sp));
        }
    }

    if (!q.empty()) {
        std::string lq = q;
        for (char& c : lq) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        std::vector<StorePackage> filtered;
        for (const auto& sp : base) {
            std::string ln = sp.name;
            for (char& c : ln) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            std::string li = sp.id;
            for (char& c : li) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (ln.find(lq) != std::string::npos || li.find(lq) != std::string::npos) {
                filtered.push_back(sp);
            }
        }
        storeCatalog_ = filtered.empty() ? osStore : filtered;
    } else {
        storeCatalog_ = std::move(base);
    }

    if (storeIndex_ >= static_cast<int>(storeCatalog_.size())) {
        storeIndex_ = std::max(0, static_cast<int>(storeCatalog_.size()) - 1);
    }
    storeScrollRow_ = 0;
}

void TVOSApp::loadDirectory(const std::string& path) {
    std::vector<FileEntryItem> entries;
    std::error_code ec;
    fs::path p(path);
    if (!fs::exists(p, ec) || !fs::is_directory(p, ec)) {
        p = platform::getHomeDir();
    }
    filesCwd_ = p.string();

    if (p.has_parent_path() && p.parent_path() != p) {
        entries.push_back({".. (Parent Folder)", p.parent_path().string(), true, 0});
    }

    std::vector<FileEntryItem> dirs, files;
    for (const auto& entry : fs::directory_iterator(p, fs::directory_options::skip_permission_denied, ec)) {
        std::string name = entry.path().filename().string();
        if (name.empty() || name[0] == '.') continue;
        bool isDir = entry.is_directory(ec);
        uint64_t sz = isDir ? 0 : entry.file_size(ec);
        FileEntryItem item{name, entry.path().string(), isDir, sz};
        if (isDir) dirs.push_back(std::move(item));
        else files.push_back(std::move(item));
    }
    auto alpha = [](const FileEntryItem& a, const FileEntryItem& b) { return a.name < b.name; };
    std::sort(dirs.begin(), dirs.end(), alpha);
    std::sort(files.begin(), files.end(), alpha);
    entries.insert(entries.end(), dirs.begin(), dirs.end());
    entries.insert(entries.end(), files.begin(), files.end());

    fileItems_ = std::move(entries);
    filesIndex_ = 0;
    filesScroll_ = 0;
}

void TVOSApp::buildSettingsRows() {
    settingsRows_.clear();
    const std::string& cat = settingsCategories_[settingsCatIndex_].name;

    auto mkToggle = [](const char* k, const char* lbl, const char* desc, bool* ptr, SettingIcon ic = SettingIcon::None, std::function<void()> cb = {}) {
        SettingRow r;
        r.type = SettingRowType::Toggle;
        r.key = k;
        r.label = lbl;
        r.description = desc;
        r.boolPtr = ptr;
        r.icon = ic;
        r.onAction = std::move(cb);
        return r;
    };
    auto mkSlider = [](const char* k, const char* lbl, int* ptr, std::function<void()> cb = {}) {
        SettingRow r;
        r.type = SettingRowType::Slider;
        r.key = k;
        r.label = lbl;
        r.intPtr = ptr;
        r.onAction = std::move(cb);
        return r;
    };
    auto mkOpt = [](const char* k, const char* lbl, std::string* ptr, std::vector<std::string> opts, std::function<void()> cb = {}) {
        SettingRow r;
        r.type = SettingRowType::Option;
        r.key = k;
        r.label = lbl;
        r.strPtr = ptr;
        r.options = std::move(opts);
        r.onAction = std::move(cb);
        return r;
    };
    auto mkAct = [](const char* lbl, const std::string& desc, std::function<void()> cb, bool danger = false, const char* val = "›") {
        SettingRow r;
        r.type = SettingRowType::Action;
        r.label = lbl;
        r.description = desc;
        r.valueText = val;
        r.danger = danger;
        r.onAction = std::move(cb);
        return r;
    };
    auto mkInfo = [](const char* lbl, const std::string& val) {
        SettingRow r;
        r.type = SettingRowType::Info;
        r.label = lbl;
        r.valueText = val;
        return r;
    };

    if (cat == "Network") {
        settingsRows_.push_back(mkToggle("wifi", "Wi-Fi", "Connect to wireless networks", &state_.wifi, SettingIcon::None, [this]() {
            buildSettingsRows();
        }));
        if (state_.wifi) {
            struct NetDef { const char* name; const char* sec; int sig; };
            std::vector<NetDef> nets = {
                {"HomeFiber_5G", "WPA3 · Excellent", 4},
                {"Guest_Lounge", "WPA2 · Good", 3},
                {"TP-Link_A9F2", "WPA2 · Fair", 2},
                {"CafeNet", "Open · Weak", 1}
            };
            auto osNets = platform::scanWifiNetworks();
            for (const auto& on : osNets) {
                bool exists = false;
                for (const auto& n : nets) if (on.first == n.name) exists = true;
                if (!exists) nets.push_back({on.first.c_str(), on.second.c_str(), 4});
            }
            for (const auto& n : nets) {
                SettingRow nr;
                nr.type = SettingRowType::NetworkItem;
                nr.icon = SettingIcon::WifiSignal;
                nr.key = "wifi";
                nr.label = n.name;
                nr.description = n.sec;
                nr.signalStrength = n.sig;
                nr.connected = (state_.connectedWifi == n.name);
                nr.connecting = (busyConnecting_ == n.name);
                nr.onAction = [this, name = std::string(n.name)]() {
                    if (state_.connectedWifi == name || !busyConnecting_.empty()) return;
                    busyConnecting_ = name;
                    busyTimer_ = 1.2f;
                    busyDone_ = [this, name]() {
                        state_.connectedWifi = name;
                        config::saveSettings(state_);
                        buildSettingsRows();
                        showToast("Connected to " + name);
                    };
                    buildSettingsRows();
                };
                settingsRows_.push_back(std::move(nr));
            }
        }
        settingsRows_.push_back(mkToggle("bt", "Bluetooth", "Remotes, headphones and controllers", &state_.bluetooth, SettingIcon::None, [this]() {
            buildSettingsRows();
        }));
        if (state_.bluetooth) {
            struct BtDef { const char* name; const char* kind; SettingIcon ic; };
            const BtDef bts[] = {
                {"Soundbar S90", "Audio", SettingIcon::Speaker},
                {"Game Controller", "Input", SettingIcon::Gamepad},
                {"Keyboard K380", "Input", SettingIcon::Keyboard}
            };
            for (const auto& b : bts) {
                SettingRow br;
                br.type = SettingRowType::NetworkItem;
                br.icon = b.ic;
                br.key = "bt";
                br.label = b.name;
                br.description = b.kind;
                br.signalStrength = 0;
                br.connected = (state_.connectedBt == b.name);
                br.connecting = (busyConnecting_ == b.name);
                br.onAction = [this, name = std::string(b.name)]() {
                    if (state_.connectedBt == name || !busyConnecting_.empty()) return;
                    busyConnecting_ = name;
                    busyTimer_ = 1.2f;
                    busyDone_ = [this, name]() {
                        state_.connectedBt = name;
                        config::saveSettings(state_);
                        buildSettingsRows();
                        showToast("Paired with " + name);
                    };
                    buildSettingsRows();
                };
                settingsRows_.push_back(std::move(br));
            }
        }
        settingsRows_.push_back(mkOpt("dns", "DNS", &state_.dns, {"Automatic", "Google 8.8.8.8", "Cloudflare 1.1.1.1"}));
        settingsRows_.push_back(mkAct("Test connection", "Run a quick speed test", [this]() {
            showToast("Download 142 Mbps · Ping 11 ms");
        }));
        settingsRows_.push_back(mkInfo("IP address", metrics_.ipAddress.empty() ? "192.168.0.42" : metrics_.ipAddress));
    } else if (cat == "Display") {
        settingsRows_.push_back(mkOpt("res", "Resolution", &state_.resolution, {"Auto", "720p", "1080p", "4K (2160p)"}));
        settingsRows_.push_back(mkOpt("hz", "Refresh rate", &state_.refreshRate, {"24 Hz", "30 Hz", "60 Hz", "120 Hz"}));
        settingsRows_.push_back(mkOpt("zoom", "Aspect ratio", &state_.aspectRatio, {"Auto", "16:9", "Zoom", "Original"}));
        settingsRows_.push_back(mkToggle("hdr", "HDR", "High dynamic range for supported content", &state_.hdr));
        settingsRows_.push_back(mkToggle("game", "Game mode", "Lower input lag for consoles and PCs", &state_.gameMode));
        settingsRows_.push_back(mkSlider("ovs", "Overscan", &state_.overscan));
        settingsRows_.push_back(mkOpt("ssv", "Screen saver", &state_.screenSaver, {"Off", "5 min", "15 min", "30 min"}));
    } else if (cat == "Wallpaper") {
        settingsRows_.push_back(mkAct("Scan local wallpapers", "Refresh images from ~/Pictures & /usr/share/backgrounds", [this]() {
            rebuildWallpapers();
            buildSettingsRows();
            showToast("Wallpapers refreshed (" + std::to_string(wallpapers_.size()) + ")");
        }));
        settingsRows_.push_back(mkAct("Browse Files for wallpaper", "Select any PNG or JPG photo as TV OS wallpaper", [this]() {
            screen_ = ActiveScreen::Files;
            loadDirectory(filesCwd_);
        }));
        for (const auto& wp : wallpapers_) {
            SettingRow wr;
            wr.type = SettingRowType::WallpaperItem;
            wr.icon = SettingIcon::Wallpaper;
            wr.label = wp.name;
            wr.description = wp.isEmbeddedOriginal ? "Default TV OS HTML wallpaper"
                           : (wp.isProcedural ? "Animated aurora theme" : wp.path);
            wr.connected = (state_.wallpaperId == wp.id || state_.wallpaperId == wp.path);
            wr.valueText = wr.connected ? "✓ Active" : "Apply";
            wr.onAction = [this, wp]() {
                state_.wallpaperId = wp.id;
                if (!wp.isProcedural && !wp.isEmbeddedOriginal) state_.customWallpaperPath = wp.path;
                applyCurrentWallpaper();
                config::saveSettings(state_);
                buildSettingsRows();
                showToast("Wallpaper: " + wp.name);
            };
            settingsRows_.push_back(std::move(wr));
        }
    } else if (cat == "Picture") {
        settingsRows_.push_back(mkOpt("mode", "Picture mode", &state_.pictureMode, {"Standard", "Vivid", "Cinema", "Sports", "Game"}));
        settingsRows_.push_back(mkSlider("bri", "Brightness", &state_.brightness));
        settingsRows_.push_back(mkSlider("con", "Contrast", &state_.contrast));
        settingsRows_.push_back(mkSlider("col", "Color", &state_.colorLevel));
        settingsRows_.push_back(mkSlider("shp", "Sharpness", &state_.sharpness));
        settingsRows_.push_back(mkToggle("mot", "Motion smoothing", "Reduces blur in fast scenes", &state_.motionSmooth));
        settingsRows_.push_back(mkToggle("night", "Night light", "Warmer colors for evening viewing", &state_.nightLight, SettingIcon::None, [this]() {
            buildSettingsRows();
        }));
        if (state_.nightLight) {
            settingsRows_.push_back(mkSlider("warm", "Warmth", &state_.warmth));
        }
    } else if (cat == "Sound") {
        settingsRows_.push_back(mkSlider("vol", "Volume", &state_.volume, [this]() {
            platform::setSystemVolume(state_.volume);
            showToast("Volume " + std::to_string(state_.volume));
        }));
        settingsRows_.push_back(mkOpt("out", "Sound output", &state_.soundOutput, {"TV speakers", "HDMI ARC", "Bluetooth", "Optical"}));
        settingsRows_.push_back(mkOpt("snd", "Sound mode", &state_.soundMode, {"Standard", "Movie", "Music", "Speech", "Sports"}));
        settingsRows_.push_back(mkToggle("atmos", "Dolby Atmos", "Spatial surround sound", &state_.dolbyAtmos));
        settingsRows_.push_back(mkToggle("nsd", "Night sound", "Evens out loud scenes", &state_.nightSound));
        settingsRows_.push_back(mkSlider("bal", "Balance", &state_.balance));
        settingsRows_.push_back(mkToggle("nav", "Navigation sounds", "Click sounds in menus", &state_.navSounds));
    } else if (cat == "Apps") {
        settingsRows_.push_back(mkToggle("upd", "Auto-update apps", "Install updates in the background", &state_.autoUpdate));
        settingsRows_.push_back(mkToggle("last", "Open last app on start", "", &state_.openLastApp));
        settingsRows_.push_back(mkToggle("unk", "Unknown sources", "Allow apps from outside the store", &state_.unknownSources));
        settingsRows_.push_back(mkToggle("sysapps", "Connect Linux & Windows OS apps", "Show all installed OS apps in Home bar", &state_.showAllSystemApps, SettingIcon::None, [this]() {
            rebuildApps();
            showToast("Home bar: " + std::to_string(apps_.size()) + " apps");
        }));
        settingsRows_.push_back(mkOpt("rate", "Download limit", &state_.downloadLimit, {"No limit", "5 Mbps", "20 Mbps"}));
        settingsRows_.push_back(mkAct("Clear app cache", "Frees about 1.2 GB", [this]() {
            showToast("App cache cleared ✓");
        }));
        settingsRows_.push_back(mkAct("Manage apps", std::to_string(apps_.size()) + " apps in Home bar", [this]() {
            rebuildApps();
            showToast(std::to_string(apps_.size()) + " apps active");
        }));
    } else if (cat == "Storage") {
        SettingRow bar;
        bar.type = SettingRowType::StorageBar;
        bar.label = "Storage";
        if (metrics_.diskTotalBytes > 0) {
            bar.description = formatBytes(metrics_.diskUsedBytes) + " used of " + formatBytes(metrics_.diskTotalBytes);
            bar.valueText = "Free " + formatBytes(metrics_.diskFreeBytes);
        } else {
            bar.description = "24.6 GB used of 64 GB";
            bar.valueText = "Apps 19 GB · Media 4 GB · System 1.6 GB · Free 39.4 GB";
        }
        settingsRows_.push_back(bar);
        settingsRows_.push_back(mkAct("Free up space", "Remove cache and temporary files", [this]() {
            showToast("Freed 1.8 GB ✓");
        }));
        settingsRows_.push_back(mkAct("Format USB drive", "Erase everything on the drive", [this]() {
            showConfirmModal("Erase all data on the USB drive?", "Confirm", [this]() {
                showToast("USB drive formatted");
            });
        }, true));
    } else if (cat == "Accessibility") {
        settingsRows_.push_back(mkOpt("tsz", "Text size", &state_.textSize, {"Small", "Medium", "Large", "Extra large"}));
        settingsRows_.push_back(mkToggle("hc", "High contrast", "Stronger borders and darker panels", &state_.highContrast));
        settingsRows_.push_back(mkToggle("rm", "Reduce motion", "Turn off animations", &state_.reduceMotion));
        settingsRows_.push_back(mkToggle("sr", "Screen reader", "Speak menu items aloud", &state_.screenReader));
        settingsRows_.push_back(mkToggle("cc", "Captions", "Show subtitles when available", &state_.captions));
        settingsRows_.push_back(mkOpt("acc", "Accent color", &state_.accent, {"Indigo", "Teal", "Rose", "Amber", "Violet"}));
    } else if (cat == "Privacy") {
        settingsRows_.push_back(mkToggle("ads", "Personalized ads", "Use viewing history for ads", &state_.personalizedAds));
        settingsRows_.push_back(mkToggle("diag", "Usage data", "Share anonymous diagnostics", &state_.usageData));
        settingsRows_.push_back(mkToggle("mic", "Microphone", "Voice search and assistant", &state_.mic));
        settingsRows_.push_back(mkToggle("cam", "Camera", "Video calls and gestures", &state_.camera));
        settingsRows_.push_back(mkToggle("pin", "PIN lock", "Require a PIN to change settings", &state_.pinLock));
        settingsRows_.push_back(mkOpt("par", "Parental controls", &state_.parental, {"Off", "TV-Y", "TV-PG", "TV-14", "TV-MA"}));
        settingsRows_.push_back(mkAct("Clear viewing history", "Delete watch and search history", [this]() {
            showConfirmModal("Delete all viewing history?", "Confirm", [this]() {
                showToast("History deleted");
            });
        }, true));
    } else if (cat == "System") {
        settingsRows_.push_back(mkOpt("lang", "Language", &state_.language, {"English", "বাংলা", "Español", "Français", "العربية", "हिन्दी"}, [this]() {
            showToast("Language set to " + state_.language);
        }));
        settingsRows_.push_back(mkOpt("tz", "Time zone", &state_.timeZone, {"Dhaka (GMT+6)", "London (GMT)", "New York (GMT-5)", "Tokyo (GMT+9)"}));
        settingsRows_.push_back(mkOpt("fmt", "Clock format", &state_.clockFormat, {"12-hour", "24-hour"}));
        settingsRows_.push_back(mkToggle("cec", "HDMI control (CEC)", "Control devices with one remote", &state_.hdmiCec));
        settingsRows_.push_back(mkToggle("wake", "Wake on network", "Turn on from the phone app", &state_.wakeOnNet));
        settingsRows_.push_back(mkOpt("pwr", "On power up", &state_.onPowerUp, {"Last state", "Home", "Standby"}));
        settingsRows_.push_back(mkOpt("slp", "Sleep timer", &state_.sleepTimer, {"Off", "30 min", "60 min", "90 min"}));
        settingsRows_.push_back(mkAct("Check for updates", "TV OS 4.2.1", [this]() {
            showToast("You are up to date ✓");
        }));
        settingsRows_.push_back(mkAct("Restart TV", "", [this]() {
            showConfirmModal("Restart the TV now?", "Confirm", [this]() {
                triggerBoot();
            });
        }));
        settingsRows_.push_back(mkAct("Factory reset", "Erase all settings and data", [this]() {
            showConfirmModal("Reset everything to factory defaults?", "Confirm", [this]() {
                resetToDefaults();
            });
        }, true));
        // THE ONLY WAY TO CLOSE THE FULLSCREEN APP
        settingsRows_.push_back(mkAct("Close app", "Exit TV OS full-screen mode", [this]() {
            showConfirmModal("Close TV OS application?", "Close app", [this]() {
                config::saveSettings(state_);
                quitConfirmed_ = true;
            });
        }, true, "Close"));
    } else if (cat == "About") {
        settingsRows_.push_back(mkInfo("Device name", metrics_.hostname.empty() ? "Living Room TV" : metrics_.hostname));
        settingsRows_.push_back(mkInfo("Model", "TVOS-55X9"));
        settingsRows_.push_back(mkInfo("Host OS", metrics_.osName + " (" + metrics_.arch + ")"));
#ifdef TVOS_NO_MOUSE
        settingsRows_.push_back(mkInfo("Software", "TV OS 4.2.1 (No Mouse)"));
#else
        settingsRows_.push_back(mkInfo("Software", "TV OS 4.2.1"));
#endif
        settingsRows_.push_back(mkInfo("Build", "2026.11.28-r3"));
        settingsRows_.push_back(mkInfo("Serial", "TV55X9-0048213"));
        settingsRows_.push_back(mkInfo("MAC address", "A4:5E:60:C1:9B:2D"));
        settingsRows_.push_back(mkInfo("Panel", "55-inch 4K OLED"));
    }

    if (settingsRowIndex_ >= static_cast<int>(settingsRows_.size())) {
        settingsRowIndex_ = std::max(0, static_cast<int>(settingsRows_.size()) - 1);
    }
}

void TVOSApp::handleEvent(const SDL_Event& ev) {
    if (ev.type == SDL_KEYDOWN) {
        onKeyDown(ev.key.keysym.sym, static_cast<SDL_Keymod>(ev.key.keysym.mod));
    } else if (ev.type == SDL_TEXTINPUT) {
        onTextInput(ev.text.text);
    } else if (ev.type == SDL_WINDOWEVENT && ev.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
        ren_.resize(ev.window.data1, ev.window.data2);
    }
}

void TVOSApp::onKeyDown(SDL_Keycode key, SDL_Keymod /*mod*/) {
    if (!bootDone_) {
        bootDone_ = true;
        return;
    }
    if (modalOpen_) {
        handleModalKey(key);
        return;
    }
    switch (screen_) {
        case ActiveScreen::Home: handleHomeKey(key); break;
        case ActiveScreen::Settings: handleSettingsKey(key); break;
        case ActiveScreen::Store: handleStoreKey(key); break;
        case ActiveScreen::Terminal: handleTerminalKey(key); break;
        case ActiveScreen::Files: handleFilesKey(key); break;
    }
}

void TVOSApp::onTextInput(const std::string& text) {
    if (!bootDone_ || modalOpen_) return;
    if (screen_ == ActiveScreen::Terminal) {
        termInput_ += text;
    } else if (screen_ == ActiveScreen::Store && storeSearchFocused_) {
        storeSearchQuery_ += text;
        refreshStoreResults();
    }
}

void TVOSApp::handleModalKey(SDL_Keycode key) {
    if (key == SDLK_LEFT) modalBtnIndex_ = 0;
    else if (key == SDLK_RIGHT || key == SDLK_TAB) modalBtnIndex_ = 1;
    else if (key == SDLK_ESCAPE || key == SDLK_BACKSPACE) modalOpen_ = false;
    else if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_SPACE) {
        if (modalBtnIndex_ == 1 && modalOnConfirm_) {
            auto fn = modalOnConfirm_;
            modalOpen_ = false;
            fn();
        } else {
            modalOpen_ = false;
        }
    }
}

void TVOSApp::handleHomeKey(SDL_Keycode key) {
    if (key == SDLK_UP) {
        homeZone_ = HomeZone::TopBar;
    } else if (key == SDLK_DOWN) {
        homeZone_ = HomeZone::Dock;
    } else if (key == SDLK_LEFT) {
        if (homeZone_ == HomeZone::TopBar) {
            topBtnIndex_ = std::max(0, topBtnIndex_ - 1);
        } else if (dockIndex_ > 0) {
            --dockIndex_;
            hnAnimTimer_ = 0.0f;
        }
    } else if (key == SDLK_RIGHT) {
        if (homeZone_ == HomeZone::TopBar) {
            topBtnIndex_ = std::min(2, topBtnIndex_ + 1);
        } else if (dockIndex_ + 1 < static_cast<int>(apps_.size())) {
            ++dockIndex_;
            hnAnimTimer_ = 0.0f;
        }
    } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_SPACE) {
        activateHomeSelection();
    } else if (key == SDLK_ESCAPE) {
        showToast("Close only via Settings → System → Close app");
    }
}

void TVOSApp::activateHomeSelection() {
    if (homeZone_ == HomeZone::TopBar) {
        screen_ = ActiveScreen::Settings;
        settingsScrollY_ = 0.0f;
        if (topBtnIndex_ == 0) {
            // Storage -> Settings(Apps or Storage)
            settingsCatIndex_ = 6; // Storage
            settingsZone_ = SettingsFocusZone::Sidebar;
            settingsRowIndex_ = 0;
        } else if (topBtnIndex_ == 1) {
            settingsCatIndex_ = 0; // Network
            settingsZone_ = SettingsFocusZone::Rows;
            settingsRowIndex_ = 1;
        } else {
            settingsCatIndex_ = 0; // Settings
            settingsZone_ = SettingsFocusZone::Sidebar;
            settingsRowIndex_ = 0;
        }
        buildSettingsRows();
        return;
    }
    if (dockIndex_ >= 0 && dockIndex_ < static_cast<int>(apps_.size())) {
        launchSelectedApp(dockIndex_);
    }
}

void TVOSApp::launchSelectedApp(int index) {
    const AppEntry& app = apps_[index];
    launchAnimIndex_ = index;
    launchAnimTimer_ = 0.6f;

    if (app.kind == AppKind::Store) {
        screen_ = ActiveScreen::Store;
        storeSearchFocused_ = false;
        refreshStoreResults();
        return;
    }
    if (app.kind == AppKind::Terminal) {
        screen_ = ActiveScreen::Terminal;
        return;
    }
    if (app.kind == AppKind::Files) {
        screen_ = ActiveScreen::Files;
        loadDirectory(filesCwd_);
        return;
    }

    std::string err;
    if (app.kind == AppKind::YouTubeTV) {
        if (platform::launchYouTubeTV(err)) showToast("Opening YouTube…");
        else showToast(err);
        return;
    }
    if (app.kind == AppKind::Netflix || app.kind == AppKind::PrimeVideo ||
        app.kind == AppKind::JioHotstar || app.kind == AppKind::AppleTV ||
        app.kind == AppKind::Browser || app.kind == AppKind::Music) {
        if (platform::launchWebKiosk(app.command, err)) showToast("Opening " + app.name + "…");
        else showToast("Opening " + app.name + "…");
        return;
    }
    if (platform::launchApp(app, err)) {
        showToast("Opening " + app.name + "…");
    } else {
        showToast("Opening " + app.name + "… (" + err + ")");
    }
}

void TVOSApp::handleSettingsKey(SDL_Keycode key) {
    if (key == SDLK_ESCAPE || key == SDLK_BACKSPACE) {
        if (settingsZone_ == SettingsFocusZone::Rows) {
            settingsZone_ = SettingsFocusZone::Sidebar;
        } else {
            config::saveSettings(state_);
            screen_ = ActiveScreen::Home;
        }
        return;
    }

    if (settingsZone_ == SettingsFocusZone::Sidebar) {
        if (key == SDLK_UP) {
            settingsCatIndex_ = std::max(0, settingsCatIndex_ - 1);
            settingsRowIndex_ = 0;
            settingsScrollY_ = 0.0f;
            buildSettingsRows();
        } else if (key == SDLK_DOWN) {
            settingsCatIndex_ = std::min(static_cast<int>(settingsCategories_.size()) - 1, settingsCatIndex_ + 1);
            settingsRowIndex_ = 0;
            settingsScrollY_ = 0.0f;
            buildSettingsRows();
        } else if (key == SDLK_RIGHT || key == SDLK_RETURN || key == SDLK_KP_ENTER) {
            if (!settingsRows_.empty()) {
                settingsZone_ = SettingsFocusZone::Rows;
                settingsRowIndex_ = 0;
            }
        }
        return;
    }

    if (settingsRows_.empty()) {
        if (key == SDLK_LEFT) settingsZone_ = SettingsFocusZone::Sidebar;
        return;
    }

    SettingRow& row = settingsRows_[settingsRowIndex_];
    if (key == SDLK_UP) {
        settingsRowIndex_ = std::max(0, settingsRowIndex_ - 1);
    } else if (key == SDLK_DOWN) {
        settingsRowIndex_ = std::min(static_cast<int>(settingsRows_.size()) - 1, settingsRowIndex_ + 1);
    } else if (key == SDLK_LEFT) {
        if (row.type == SettingRowType::Slider || row.type == SettingRowType::Option) activateSettingsRow(row, -1);
        else settingsZone_ = SettingsFocusZone::Sidebar;
    } else if (key == SDLK_RIGHT) {
        if (row.type == SettingRowType::Slider || row.type == SettingRowType::Option) activateSettingsRow(row, +1);
    } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_SPACE) {
        activateSettingsRow(row, +1);
    }
}

void TVOSApp::activateSettingsRow(SettingRow& row, int dir) {
    if (row.type == SettingRowType::Toggle && row.boolPtr) {
        *row.boolPtr = !(*row.boolPtr);
        config::saveSettings(state_);
        if (row.onAction) row.onAction();
    } else if (row.type == SettingRowType::Slider && row.intPtr) {
        *row.intPtr = std::clamp(*row.intPtr + dir * 5, 0, 100);
        config::saveSettings(state_);
        if (row.onAction) row.onAction();
    } else if (row.type == SettingRowType::Option && row.strPtr && !row.options.empty()) {
        int idx = 0;
        for (int i = 0; i < static_cast<int>(row.options.size()); ++i) {
            if (row.options[i] == *row.strPtr) { idx = i; break; }
        }
        idx = (idx + dir + static_cast<int>(row.options.size())) % static_cast<int>(row.options.size());
        *row.strPtr = row.options[idx];
        config::saveSettings(state_);
        if (row.onAction) row.onAction();
    } else if ((row.type == SettingRowType::Action || row.type == SettingRowType::NetworkItem ||
                row.type == SettingRowType::WallpaperItem) && row.onAction) {
        row.onAction();
    }
}

void TVOSApp::handleStoreKey(SDL_Keycode key) {
    if (key == SDLK_ESCAPE) {
        if (storeSearchFocused_) storeSearchFocused_ = false;
        else screen_ = ActiveScreen::Home;
        return;
    }
    if (storeSearchFocused_) {
        if (key == SDLK_BACKSPACE && !storeSearchQuery_.empty()) {
            storeSearchQuery_.pop_back();
            refreshStoreResults();
        } else if (key == SDLK_DOWN || key == SDLK_RETURN || key == SDLK_KP_ENTER) {
            storeSearchFocused_ = false;
        }
        return;
    }

    const int cols = 4;
    const int n = static_cast<int>(storeCatalog_.size());
    if (key == SDLK_UP) {
        if (storeIndex_ < cols) storeSearchFocused_ = true;
        else storeIndex_ = std::max(0, storeIndex_ - cols);
    } else if (key == SDLK_DOWN && n > 0) {
        storeIndex_ = std::min(n - 1, storeIndex_ + cols);
    } else if (key == SDLK_LEFT && n > 0) {
        storeIndex_ = std::max(0, storeIndex_ - 1);
    } else if (key == SDLK_RIGHT && n > 0) {
        storeIndex_ = std::min(n - 1, storeIndex_ + 1);
    } else if (key == SDLK_BACKSPACE) {
        screen_ = ActiveScreen::Home;
    } else if ((key == SDLK_RETURN || key == SDLK_KP_ENTER) && n > 0) {
        installFocusedStorePackage();
    } else if (key == SDLK_SLASH) {
        storeSearchFocused_ = true;
    }
}

void TVOSApp::installFocusedStorePackage() {
    if (storeIndex_ < 0 || storeIndex_ >= static_cast<int>(storeCatalog_.size())) return;
    StorePackage& pkg = storeCatalog_[storeIndex_];
    if (pkg.installed) {
        AppEntry tmp;
        tmp.name = pkg.name;
        tmp.command = pkg.launchCmd.empty() ? pkg.id : pkg.launchCmd;
        tmp.kind = (tmp.command.rfind("http", 0) == 0) ? AppKind::WebKiosk : AppKind::NativeOS;
        std::string err;
        platform::launchApp(tmp, err);
        showToast("Opening " + pkg.name + "…");
        return;
    }

    bool isWebStream = (pkg.launchCmd.rfind("http", 0) == 0 || pkg.launchCmd == "internal_files");
    if (isWebStream) {
        pkg.installed = true;
        pkg.summary = "On your home screen";
        config::addCustomApp(pkg.name, pkg.launchCmd, pkg.badge);
        rebuildApps();
        showToast(pkg.name + " installed ✓");
        return;
    }

    showToast("Installing " + pkg.name + "…");
    render();
    std::string log;
    bool ok = platform::installStorePackage(pkg.id, log);
    if (ok) {
        pkg.installed = true;
        pkg.summary = "On your home screen";
        config::addCustomApp(pkg.name, pkg.launchCmd.empty() ? pkg.id : pkg.launchCmd, pkg.badge);
        rebuildApps();
        showToast(pkg.name + " installed ✓");
    } else {
        // Fallback: pin entry if package is not in apt cache or user lacks sudo
        config::addCustomApp(pkg.name, pkg.launchCmd.empty() ? pkg.id : pkg.launchCmd, pkg.badge);
        pkg.installed = true;
        pkg.summary = "On your home screen";
        rebuildApps();
        showToast(pkg.name + " pinned to Home Bar");
    }
}

void TVOSApp::handleTerminalKey(SDL_Keycode key) {
    if (key == SDLK_ESCAPE) {
        screen_ = ActiveScreen::Home;
        return;
    }
    if (key == SDLK_BACKSPACE) {
        if (!termInput_.empty()) termInput_.pop_back();
    } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
        std::string cmd = trimCopy(termInput_);
        termInput_.clear();
        termHistoryIndex_ = -1;
        if (!cmd.empty()) {
            termHistory_.push_back(cmd);
            executeTerminalLine(cmd);
        } else {
            appendTerminalLine("tv@tvos:~$ ");
        }
    } else if (key == SDLK_UP) {
        if (!termHistory_.empty()) {
            if (termHistoryIndex_ < 0) termHistoryIndex_ = static_cast<int>(termHistory_.size()) - 1;
            else termHistoryIndex_ = std::max(0, termHistoryIndex_ - 1);
            termInput_ = termHistory_[termHistoryIndex_];
        }
    } else if (key == SDLK_DOWN) {
        if (!termHistory_.empty() && termHistoryIndex_ >= 0) {
            if (termHistoryIndex_ + 1 < static_cast<int>(termHistory_.size())) {
                ++termHistoryIndex_;
                termInput_ = termHistory_[termHistoryIndex_];
            } else {
                termHistoryIndex_ = -1;
                termInput_.clear();
            }
        }
    } else if (key == SDLK_PAGEUP) {
        termScrollOffset_ += 6;
    } else if (key == SDLK_PAGEDOWN) {
        termScrollOffset_ = std::max(0, termScrollOffset_ - 6);
    }
}

void TVOSApp::appendTerminalLine(const std::string& line) {
    std::istringstream iss(line);
    std::string sub;
    if (line.empty()) termLines_.push_back("");
    else while (std::getline(iss, sub)) termLines_.push_back(sub);
    if (termLines_.size() > 600) termLines_.erase(termLines_.begin(), termLines_.begin() + (termLines_.size() - 600));
    termScrollOffset_ = 0;
}

void TVOSApp::executeTerminalLine(const std::string& line) {
    appendTerminalLine("tv@tvos:~$ " + line);
    auto args = splitShellArgs(line);
    if (args.empty()) return;
    const std::string& c = args[0];

    if (c == "help") {
        appendTerminalLine("help  clear  date  whoami  uname  neofetch  ls  pwd  echo  ip  ping  free  df");
        appendTerminalLine("open <url>  yt  accent <name>  addapp \"Name\" \"cmd\"  removeapp \"Name\"  install <pkg>  wallpaper <id|path>  rescan  settings  reboot  exit");
        return;
    }
    if (c == "yt" || c == "youtube") {
        std::string err;
        if (platform::launchYouTubeTV(err)) appendTerminalLine("Opening YouTube TV in Browser Engine Lite...");
        else appendTerminalLine("Error: " + err);
        return;
    }
    if (c == "open" && args.size() >= 2) {
        std::string err;
        if (platform::launchWebKiosk(args[1], err)) appendTerminalLine("Opened in Browser Engine Lite: " + args[1]);
        else appendTerminalLine("Error: " + err);
        return;
    }
    if (c == "clear") { termLines_.clear(); return; }
    if (c == "exit") { screen_ = ActiveScreen::Home; return; }
    if (c == "settings") { screen_ = ActiveScreen::Settings; buildSettingsRows(); return; }
    if (c == "reboot") { screen_ = ActiveScreen::Home; triggerBoot(); return; }
    if (c == "whoami") { appendTerminalLine("tv"); return; }
    if (c == "uname") { appendTerminalLine("TV OS 4.2.1 " + metrics_.osName + " " + metrics_.arch); return; }
    if (c == "neofetch") {
        appendTerminalLine("tv@tvos");
        appendTerminalLine("-------");
        appendTerminalLine("OS: TV OS 4.2.1 (" + metrics_.osName + ")");
        appendTerminalLine("Host: " + metrics_.hostname);
        appendTerminalLine("Display: " + state_.resolution + " @ " + state_.refreshRate);
        appendTerminalLine("Sound: " + state_.soundOutput);
        appendTerminalLine("Apps: " + std::to_string(apps_.size()));
        if (metrics_.diskTotalBytes > 0) {
            appendTerminalLine("Storage: " + formatBytes(metrics_.diskUsedBytes) + " / " + formatBytes(metrics_.diskTotalBytes));
        } else {
            appendTerminalLine("Storage: 24.6 GB / 64 GB");
        }
        return;
    }
    if (c == "accent") {
        if (args.size() < 2) { appendTerminalLine("Usage: accent indigo | teal | rose | amber | violet"); return; }
        std::string nm = args[1];
        nm[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(nm[0])));
        for (size_t i = 1; i < nm.size(); ++i) nm[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(nm[i])));
        if (nm != "Indigo" && nm != "Teal" && nm != "Rose" && nm != "Amber" && nm != "Violet") {
            appendTerminalLine("Usage: accent indigo | teal | rose | amber | violet");
            return;
        }
        state_.accent = nm;
        config::saveSettings(state_);
        appendTerminalLine("Accent set to " + nm);
        return;
    }
    if (c == "addapp") {
        if (args.size() < 3) { appendTerminalLine("Usage: addapp \"App Name\" \"command\""); return; }
        std::string cmdStr;
        for (size_t i = 2; i < args.size(); ++i) { if (i > 2) cmdStr += ' '; cmdStr += args[i]; }
        config::addCustomApp(args[1], cmdStr, "TERM");
        rebuildApps();
        lastCustomAppsMTime_ = config::getCustomAppsMTime();
        appendTerminalLine("Added '" + args[1] + "' -> Home Apps Bar!");
        showToast(args[1] + " added to Home bar ✓");
        return;
    }
    if (c == "removeapp") {
        if (args.size() < 2) { appendTerminalLine("Usage: removeapp \"App Name\""); return; }
        if (config::removeCustomApp(args[1])) {
            rebuildApps();
            appendTerminalLine("Removed '" + args[1] + "'.");
        } else {
            appendTerminalLine("Not found: " + args[1]);
        }
        return;
    }
    if (c == "wallpaper") {
        if (args.size() < 2) { appendTerminalLine("Usage: wallpaper original_tvos | emerald_aurora | <image_path>"); return; }
        if (fs::exists(args[1])) { state_.wallpaperId = "custom_path"; state_.customWallpaperPath = args[1]; }
        else state_.wallpaperId = args[1];
        rebuildWallpapers();
        applyCurrentWallpaper();
        config::saveSettings(state_);
        appendTerminalLine("Wallpaper set to " + args[1]);
        return;
    }
    if (c == "rescan") {
        rebuildWallpapers();
        rebuildApps();
        appendTerminalLine("Apps in Home bar: " + std::to_string(apps_.size()));
        return;
    }
    if (c == "install") {
        if (args.size() < 2) { appendTerminalLine("Usage: install <pkg>"); return; }
        appendTerminalLine("Installing '" + args[1] + "'...");
        std::string log;
        bool ok = platform::installStorePackage(args[1], log);
        appendTerminalLine(log);
        if (ok) {
            config::addCustomApp(args[1], args[1], "PKG");
            rebuildApps();
            appendTerminalLine("Added '" + args[1] + "' to Home bar.");
        }
        return;
    }

    std::string newCwd;
    std::string out = platform::runShellCommand(line, termCwd_, newCwd);
    if (!newCwd.empty()) termCwd_ = newCwd;
    if (!out.empty()) appendTerminalLine(out);
}

void TVOSApp::handleFilesKey(SDL_Keycode key) {
    if (key == SDLK_ESCAPE || key == SDLK_BACKSPACE) {
        screen_ = ActiveScreen::Home;
        return;
    }
    if (fileItems_.empty()) return;
    if (key == SDLK_UP) filesIndex_ = std::max(0, filesIndex_ - 1);
    else if (key == SDLK_DOWN) filesIndex_ = std::min(static_cast<int>(fileItems_.size()) - 1, filesIndex_ + 1);
    else if (key == SDLK_LEFT) {
        fs::path p(filesCwd_);
        if (p.has_parent_path() && p.parent_path() != p) loadDirectory(p.parent_path().string());
    } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_RIGHT) {
        const auto& item = fileItems_[filesIndex_];
        if (item.isDir) {
            loadDirectory(item.fullPath);
        } else if (isImagePath(item.fullPath)) {
            state_.wallpaperId = "custom_path";
            state_.customWallpaperPath = item.fullPath;
            rebuildWallpapers();
            applyCurrentWallpaper();
            config::saveSettings(state_);
            showToast("Wallpaper set to " + item.name);
        } else {
            std::string err;
            #ifdef _WIN32
            platform::launchCommandDetached("\"" + item.fullPath + "\"", err);
            #else
            platform::launchCommandDetached("xdg-open \"" + item.fullPath + "\"", err);
            #endif
            showToast("Opening " + item.name + "…");
        }
    }
}

void TVOSApp::showConfirmModal(const std::string& question, const std::string& confirmLabel,
                               std::function<void()> onConfirm) {
    modalOpen_ = true;
    modalQuestion_ = question;
    modalConfirmLabel_ = confirmLabel;
    modalBtnIndex_ = 0;
    modalOnConfirm_ = std::move(onConfirm);
}

void TVOSApp::showToast(const std::string& msg) {
    toastMsg_ = msg;
    toastTimer_ = 2.2f;
}

void TVOSApp::triggerBoot() {
    bootTimer_ = 0.0f;
    bootDone_ = false;
}

void TVOSApp::resetToDefaults() {
    state_ = AppState{};
    config::saveSettings(state_);
    settingsCatIndex_ = 0;
    settingsRowIndex_ = 0;
    settingsZone_ = SettingsFocusZone::Sidebar;
    rebuildWallpapers();
    applyCurrentWallpaper();
    rebuildApps();
    buildSettingsRows();
    triggerBoot();
    showToast("Resetting…");
}

void TVOSApp::update(float dt) {
    spinTime_ += dt;
    if (hnAnimTimer_ < 1.0f) {
        hnAnimTimer_ = std::min(1.0f, hnAnimTimer_ + dt / 0.45f);
    }
    if (launchAnimTimer_ > 0.0f) {
        launchAnimTimer_ = std::max(0.0f, launchAnimTimer_ - dt);
        if (launchAnimTimer_ <= 0.0f) launchAnimIndex_ = -1;
    }

    if (!bootDone_) {
        bootTimer_ += dt;
        if (bootTimer_ >= 1.5f) bootDone_ = true;
    }
    if (toastTimer_ > 0.0f) {
        toastTimer_ = std::max(0.0f, toastTimer_ - dt);
    }
    if (!busyConnecting_.empty()) {
        busyTimer_ -= dt;
        if (busyTimer_ <= 0.0f) {
            busyConnecting_.clear();
            auto fn = std::move(busyDone_);
            busyDone_ = nullptr;
            if (fn) fn();
        }
    }

    syncPollTimer_ += dt;
    if (syncPollTimer_ >= 1.0f) {
        syncPollTimer_ = 0.0f;
        uint64_t mt = config::getCustomAppsMTime();
        if (mt != lastCustomAppsMTime_) {
            lastCustomAppsMTime_ = mt;
            rebuildApps();
            showToast("Terminal updated Home bar");
        }
    }

    metricsPollTimer_ += dt;
    if (metricsPollTimer_ >= 8.0f) {
        metricsPollTimer_ = 0.0f;
        refreshMetrics();
    }

    // Exact HTML hmark() dock scroll math (using homeUnit = min(w/1280, h/720)):
    float u = ren_.homeUnit();
    float dockW = ren_.width() - (76.0f + 77.0f) * u;
    float pad = 26.0f * u;
    float cardW = 186.0f * u;
    float step = (186.0f + 35.0f) * u;
    float offsetLeft = dockIndex_ * step;
    float L = 20.0f * u + offsetLeft + dockTargetScrollX_;
    float R = L + cardW;
    if (R > dockW - pad) dockTargetScrollX_ -= R - (dockW - pad);
    if (L < pad) dockTargetScrollX_ += pad - L;
    dockTargetScrollX_ = std::min(0.0f, dockTargetScrollX_);

    if (state_.reduceMotion) {
        dockScrollX_ = dockTargetScrollX_;
    } else {
        float k = std::min(1.0f, dt * 11.0f);
        dockScrollX_ += (dockTargetScrollX_ - dockScrollX_) * k;
    }
}

void TVOSApp::render() {
    ren_.beginFrame();

    float bright01 = std::clamp(state_.brightness / 100.0f, 0.25f, 1.0f);
    bool settingsBackdrop = (screen_ == ActiveScreen::Settings);
    ren_.renderWallpaper(settingsBackdrop, bright01, state_.nightLight, state_.warmth);

    if (screen_ == ActiveScreen::Settings) {
        renderSettings();
    } else {
        renderHome();
        if (screen_ == ActiveScreen::Store) renderStoreWindow();
        else if (screen_ == ActiveScreen::Terminal) renderTerminalWindow();
        else if (screen_ == ActiveScreen::Files) renderFilesWindow();
    }

    if (modalOpen_) renderModal();
    if (toastTimer_ > 0.0f) renderToast();
    if (!bootDone_) renderBootSplash();

    ren_.endFrame();
}

void TVOSApp::renderBootSplash() {
    float alphaF = 1.0f;
    if (bootTimer_ > 0.9f) alphaF = std::max(0.0f, 1.0f - (bootTimer_ - 0.9f) / 0.6f);
    uint8_t a = static_cast<uint8_t>(255.0f * alphaF);
    float r = ren_.rem(textZoom());
    ren_.fillRect(0, 0, ren_.width(), ren_.height(), {2, 3, 10, a});
    int cx = ren_.width() / 2;
    int cy = ren_.height() / 2;
    float pulse = state_.reduceMotion ? 1.0f : (1.0f + 0.07f * (1.0f - std::cos(spinTime_ * 3.9f)));
    int outerR = static_cast<int>(2.5f * r * pulse);
    ren_.drawConicRing(cx, cy - static_cast<int>(1.1f * r), outerR, 0, spinTime_ * 120.0f, accentColor());
    ren_.drawText("Starting TV OS…", cx, cy + static_cast<int>(2.9f * r),
                  static_cast<int>(1.0f * r), {154, 164, 200, a}, FontKind::UiRegular, 1, 1);
}

void TVOSApp::renderHome() {
    float u = ren_.homeUnit();
    int w = ren_.width();
    int h = ren_.height();

    std::string ampm, dateStr, greetStr;
    std::string clockStr = formatClockParts(state_.clockFormat, ampm, dateStr, greetStr);

    // .gr: left:82em; top:36em; font-size:15em; letter-spacing:.3em; opacity:.85
    ren_.drawSpacedText(greetStr, static_cast<int>(82 * u), static_cast<int>(36 * u),
                        static_cast<int>(15 * u), {243, 245, 255, 217}, FontKind::OutfitRegular, 4.5f * u, 0, 0);

    // .ck: left:76em; top:62em; gap:14em
    int ckX = static_cast<int>(76 * u);
    int ckY = static_cast<int>(62 * u);
    int clkSz = static_cast<int>(76 * u);
    ren_.drawText(clockStr, ckX, ckY, clkSz, {255, 255, 255, 255}, FontKind::OutfitLight, 0, 0);
    int clkW = ren_.measureTextWidth(clockStr, clkSz, FontKind::OutfitLight);

    int curX = ckX + clkW + static_cast<int>(14 * u);
    int baseLineY = ckY + static_cast<int>(47 * u);
    if (!ampm.empty()) {
        ren_.drawSpacedText(ampm, curX, baseLineY, static_cast<int>(22 * u),
                            {243, 245, 255, 255}, FontKind::OutfitRegular, 1.7f * u, 0, 0);
        curX += ren_.measureSpacedTextWidth(ampm, static_cast<int>(22 * u), FontKind::OutfitRegular, 1.7f * u) + static_cast<int>(20 * u);
    } else {
        curX += static_cast<int>(6 * u);
    }
    // divider bar: width 1.5em, height 36em
    ren_.fillRect(curX, ckY + static_cast<int>(32 * u), std::max(1, static_cast<int>(1.5f * u)),
                  static_cast<int>(36 * u), {255, 255, 255, 128});
    curX += static_cast<int>(21 * u);
    ren_.drawSpacedText(dateStr, curX, ckY + static_cast<int>(51 * u), static_cast<int>(17 * u),
                        {243, 245, 255, 204}, FontKind::OutfitRegular, 3.7f * u, 0, 0);

    // .tr: right:75em; top:78em; gap:23em; 3 .ib circles 53em x 53em
    int ibSize = static_cast<int>(53 * u);
    int ibGap = static_cast<int>(23 * u);
    int trRight = static_cast<int>(75 * u);
    int trTop = static_cast<int>(78 * u);
    for (int i = 0; i < 3; ++i) {
        int bx = w - trRight - (3 - i) * ibSize - (2 - i) * ibGap;
        bool focused = (homeZone_ == HomeZone::TopBar && topBtnIndex_ == i);
        int drawSz = focused ? static_cast<int>(ibSize * 1.15f) : ibSize;
        int cx = bx + ibSize / 2;
        int cy = trTop + ibSize / 2;
        if (focused) {
            ren_.fillCircle(cx, cy, drawSz / 2 + static_cast<int>(10 * u), {255, 255, 255, 48});
            ren_.fillCircle(cx, cy, drawSz / 2, {255, 255, 255, 235});
        } else {
            ren_.fillCircle(cx, cy, drawSz / 2, {20, 24, 22, 115});
            ren_.strokeCircle(cx, cy, drawSz / 2, std::max(1, static_cast<int>(1.5f * u)), {255, 255, 255, 76});
        }
        Color icCol = focused ? Color{17, 17, 17, 255} : Color{243, 245, 255, 255};
        int icSz = static_cast<int>(26 * u * (focused ? 1.15f : 1.0f));
        if (i == 0) ren_.drawIconUsbStorage(cx, cy, icSz, icCol);
        else if (i == 1) ren_.drawIconWifi(cx, cy, icSz, icCol, metrics_.wifiConnected ? 3 : 2);
        else ren_.drawIconSettingsDashed(cx, cy, icSz, icCol);
    }

    // .cap: right:76em; top:148em; font-size:17em; opacity:.92 -> "Matchday Showdown"
    ren_.drawText("Matchday Showdown", w - static_cast<int>(76 * u), static_cast<int>(148 * u),
                  static_cast<int>(17 * u), {243, 245, 255, 235}, FontKind::OutfitRegular, 2, 0);

    // #hn: left:93em; bottom:233em; font-size:58em; font-weight:300
    if (!apps_.empty() && dockIndex_ >= 0 && dockIndex_ < static_cast<int>(apps_.size())) {
        float t = state_.reduceMotion ? 1.0f : hnAnimTimer_;
        float ease = 1.0f - std::pow(1.0f - t, 3.0f);
        int slideOff = static_cast<int>(-18.0f * u * (1.0f - ease));
        float baseAlpha = (homeZone_ == HomeZone::Dock) ? 1.0f : 0.4f;
        uint8_t hnAlpha = static_cast<uint8_t>(255.0f * baseAlpha * ease);
        ren_.drawText(apps_[dockIndex_].name, static_cast<int>(93 * u) + slideOff,
                      h - static_cast<int>(233 * u), static_cast<int>(58 * u),
                      {255, 255, 255, hnAlpha}, FontKind::OutfitLight, 0, 2);
    }

    // .dk: left:76em; right:77em; bottom:28em; height:164em; border:2em solid rgba(255,255,255,.25); border-radius:48em
    int dkX = static_cast<int>(76 * u);
    int dkW = w - static_cast<int>((76 + 77) * u);
    int dkH = static_cast<int>(164 * u);
    int dkY = h - static_cast<int>(28 * u) - dkH;
    int dkRad = static_cast<int>(48 * u);
    ren_.fillRoundedRect(dkX, dkY, dkW, dkH, dkRad, {255, 255, 255, 11});
    ren_.strokeRoundedRect(dkX, dkY, dkW, dkH, dkRad, std::max(1, static_cast<int>(2 * u)), {255, 255, 255, 64});

    // Clip vertically expanded by 90em like CSS clip-path: inset(-90em 0 -90em 0)
    ren_.pushClip(dkX, dkY - static_cast<int>(90 * u), dkW, dkH + static_cast<int>(180 * u));

    int cardW = static_cast<int>(186 * u);
    int cardH = static_cast<int>(104 * u);
    int cardGap = static_cast<int>(35 * u);
    int cardRad = static_cast<int>(15 * u);
    int baseTrackX = dkX + static_cast<int>(20 * u) + static_cast<int>(std::round(dockScrollX_));
    int cardBaseY = dkY + (dkH - cardH) / 2;

    for (int i = 0; i < static_cast<int>(apps_.size()); ++i) {
        int cx = baseTrackX + i * (cardW + cardGap);
        if (cx + cardW < dkX - static_cast<int>(60 * u) || cx > dkX + dkW + static_cast<int>(60 * u)) continue;

        const AppEntry& app = apps_[i];
        bool focused = (homeZone_ == HomeZone::Dock && dockIndex_ == i);
        float sc = focused ? 1.10f : 1.0f;
        uint8_t cardAlpha = 255;
        if (launchAnimIndex_ == i && launchAnimTimer_ > 0.0f) {
            float p = 1.0f - launchAnimTimer_ / 0.6f; // 0 -> 1
            float bump = std::sin(p * 3.14159f);
            sc += 0.25f * bump;
            cardAlpha = static_cast<uint8_t>(255.0f * (1.0f - 0.4f * bump));
        }

        int dw = static_cast<int>(std::round(cardW * sc));
        int dh = static_cast<int>(std::round(cardH * sc));
        int dx = cx - (dw - cardW) / 2;
        int dy = cardBaseY - (dh - cardH) / 2;
        int dr = static_cast<int>(std::round(cardRad * sc));

        if (focused) {
            // Subtle soft multi-layer outer glow around the focused tile
            int g3 = std::max(3, static_cast<int>(std::round(5.0f * u)));
            int g2 = std::max(2, static_cast<int>(std::round(3.0f * u)));
            int g1 = std::max(1, static_cast<int>(std::round(1.5f * u)));
            ren_.fillRoundedRect(dx - g3, dy - g3, dw + g3 * 2, dh + g3 * 2, dr + g3, {255, 255, 255, 11});
            ren_.fillRoundedRect(dx - g2, dy - g2, dw + g2 * 2, dh + g2 * 2, dr + g2, {255, 255, 255, 20});
            ren_.fillRoundedRect(dx - g1, dy - g1, dw + g1 * 2, dh + g1 * 2, dr + g1, {255, 255, 255, 34});
        }

        // Exact CSS backgrounds for each tile class
        if (app.kind == AppKind::YouTubeTV || app.kind == AppKind::Netflix) {
            ren_.fillRoundedRect(dx, dy, dw, dh, dr, {255, 255, 255, cardAlpha});
        } else if (app.kind == AppKind::PrimeVideo) {
            ren_.fillGradientRoundedRect(dx, dy, dw, dh, dr,
                {{0.0f, {26, 140, 255, cardAlpha}}, {1.0f, {10, 104, 240, cardAlpha}}}, 135.0f);
        } else if (app.kind == AppKind::JioHotstar) {
            ren_.fillGradientRoundedRect(dx, dy, dw, dh, dr,
                {{0.0f, {0, 180, 255, cardAlpha}}, {0.55f, {123, 63, 242, cardAlpha}}, {1.0f, {255, 10, 120, cardAlpha}}}, 110.0f);
        } else if (app.kind == AppKind::AppleTV) {
            ren_.fillGradientRoundedRect(dx, dy, dw, dh, dr,
                {{0.0f, {42, 42, 44, cardAlpha}}, {1.0f, {20, 20, 22, cardAlpha}}}, 160.0f);
        } else if (app.kind == AppKind::Store) {
            ren_.fillGradientRoundedRect(dx, dy, dw, dh, dr,
                {{0.0f, {47, 123, 255, cardAlpha}}, {1.0f, {20, 200, 216, cardAlpha}}}, 135.0f);
        } else if (app.kind == AppKind::Terminal) {
            ren_.fillRoundedRect(dx, dy, dw, dh, dr, {11, 14, 19, cardAlpha});
            ren_.strokeRoundedRect(dx, dy, dw, dh, dr, std::max(1, static_cast<int>(2 * u * sc)), {255, 255, 255, 36});
        } else if (app.kind == AppKind::Browser) {
            ren_.fillGradientRoundedRect(dx, dy, dw, dh, dr,
                {{0.0f, {123, 92, 255, cardAlpha}}, {1.0f, {208, 76, 255, cardAlpha}}}, 135.0f);
        } else if (app.kind == AppKind::Files) {
            ren_.fillGradientRoundedRect(dx, dy, dw, dh, dr,
                {{0.0f, {255, 176, 32, cardAlpha}}, {1.0f, {255, 122, 24, cardAlpha}}}, 135.0f);
        } else if (app.kind == AppKind::Music) {
            ren_.fillGradientRoundedRect(dx, dy, dw, dh, dr,
                {{0.0f, {255, 77, 109, cardAlpha}}, {1.0f, {201, 24, 74, cardAlpha}}}, 135.0f);
        } else {
            // .gn generic / Store / Terminal / OS tile: 135deg #3a4a66 -> #1d2638
            ren_.fillGradientRoundedRect(dx, dy, dw, dh, dr,
                {{0.0f, {58, 74, 102, cardAlpha}}, {1.0f, {29, 38, 56, cardAlpha}}}, 135.0f);
        }

        if (focused) {
            // Narrow crisp selection border (~2px at 1080p)
            ren_.strokeRoundedRect(dx, dy, dw, dh, dr, std::max(1, static_cast<int>(std::round(1.35f * u))), {255, 255, 255, 215});
        }

        int midX = dx + dw / 2;
        int midY = dy + dh / 2;

        if (app.kind == AppKind::YouTubeTV) {
            int iconW = static_cast<int>(34 * u * sc);
            int txtSz = static_cast<int>(28 * u * sc);
            int txtW = ren_.measureTextWidth("YouTube", txtSz, FontKind::OutfitSemiBold);
            int gap = static_cast<int>(5 * u * sc);
            int left = midX - (iconW + gap + txtW) / 2;
            ren_.drawIconYouTube(left + iconW / 2, midY, iconW);
            ren_.drawText("YouTube", left + iconW + gap, midY, txtSz, {15, 15, 15, cardAlpha}, FontKind::OutfitSemiBold, 0, 1);
        } else if (app.kind == AppKind::Netflix) {
            ren_.drawText("NETFLIX", midX, midY, static_cast<int>(54 * u * sc),
                          {229, 9, 20, cardAlpha}, FontKind::BebasNeue, 1, 1);
        } else if (app.kind == AppKind::PrimeVideo) {
            ren_.drawText("prime video", midX, midY - static_cast<int>(6 * u * sc),
                          static_cast<int>(27 * u * sc), {255, 255, 255, cardAlpha}, FontKind::OutfitSemiBold, 1, 1);
            ren_.drawPrimeSmile(midX, midY + static_cast<int>(16 * u * sc),
                                static_cast<int>(66 * u * sc), {255, 255, 255, cardAlpha});
        } else if (app.kind == AppKind::JioHotstar) {
            int starR = static_cast<int>(14 * u * sc);
            int txtSz = static_cast<int>(25 * u * sc);
            int txtW = ren_.measureTextWidth("JioHotstar", txtSz, FontKind::OutfitSemiBold);
            int gap = static_cast<int>(6 * u * sc);
            int left = midX - (starR * 2 + gap + txtW) / 2;
            ren_.drawFourPointStar(left + starR, midY, starR, {255, 255, 255, cardAlpha});
            ren_.drawText("JioHotstar", left + starR * 2 + gap, midY, txtSz,
                          {255, 255, 255, cardAlpha}, FontKind::OutfitSemiBold, 0, 1);
        } else if (app.kind == AppKind::AppleTV) {
            ren_.drawRainbowText("tv", midX, midY, static_cast<int>(60 * u * sc), FontKind::OutfitMedium, 1, 1);
        } else if (app.kind == AppKind::Store) {
            int iconSz = static_cast<int>(30 * u * sc);
            int txtSz = static_cast<int>(26 * u * sc);
            int txtW = ren_.measureTextWidth("Store", txtSz, FontKind::OutfitSemiBold);
            int gap = static_cast<int>(6 * u * sc);
            int left = midX - (iconSz + gap + txtW) / 2;
            ren_.drawIconStoreBag(left + iconSz / 2, midY, iconSz, {255, 255, 255, cardAlpha});
            ren_.drawText("Store", left + iconSz + gap, midY, txtSz,
                          {255, 255, 255, cardAlpha}, FontKind::OutfitSemiBold, 0, 1);
        } else if (app.kind == AppKind::Terminal) {
            ren_.drawText(">_ Terminal", midX, midY, static_cast<int>(22 * u * sc),
                          {76, 255, 154, cardAlpha}, FontKind::Mono, 1, 1);
        } else if (app.kind == AppKind::Browser || app.kind == AppKind::Files || app.kind == AppKind::Music) {
            ren_.drawText(app.name, midX, midY, static_cast<int>(26 * u * sc),
                          {255, 255, 255, cardAlpha}, FontKind::OutfitSemiBold, 1, 1);
        } else {
            // .gn generic app tile
            std::string badge = app.badge.empty() ? "APP" : upperCopy(app.badge);
            ren_.drawText(badge, midX, midY - static_cast<int>(15 * u * sc),
                          static_cast<int>(20 * u * sc), {200, 220, 255, cardAlpha}, FontKind::Mono, 1, 1);
            ren_.drawText(app.name, midX, midY + static_cast<int>(16 * u * sc),
                          static_cast<int>(19 * u * sc), {255, 255, 255, cardAlpha},
                          FontKind::OutfitSemiBold, 1, 1, dw - static_cast<int>(20 * u));
        }
    }
    ren_.popClip();
}

void TVOSApp::renderSettings() {
    float r = ren_.rem(textZoom());
    int w = ren_.width();
    int h = ren_.height();
    Color ac = accentColor();
    Color glassBg = state_.highContrast ? Color{10, 12, 24, 224} : Color{255, 255, 255, 19};
    Color glassLine = state_.highContrast ? Color{255, 255, 255, 255} : Color{255, 255, 255, 41};
    Color mutedCol = state_.highContrast ? Color{224, 228, 255, 255} : Color{154, 164, 200, 255};
    Color txtCol{243, 245, 255, 255};

    // .app: grid-template-columns: 19rem 1fr; gap: 1.4rem; padding: 1.6rem 2rem 4rem
    int padX = static_cast<int>(2.0f * r);
    int padTop = static_cast<int>(1.6f * r);
    int padBot = static_cast<int>(4.0f * r);
    int sideW = static_cast<int>(19.0f * r);
    int gap = static_cast<int>(1.4f * r);
    int panelH = h - padTop - padBot;
    int glassRad = static_cast<int>(1.6f * r);

    // Left .side.glass
    ren_.fillGlassCard(padX, padTop, sideW, panelH, glassRad, glassBg, glassLine, false, ac);

    // .logo: spinning conic circle 1.9rem + "TV OS" 1.25rem bold
    int logoCx = padX + static_cast<int>(2.65f * r);
    int logoCy = padTop + static_cast<int>(2.45f * r);
    ren_.drawConicRing(logoCx, logoCy, static_cast<int>(0.95f * r), 0, spinTime_ * 40.0f, ac);
    ren_.drawText("TV OS", padX + static_cast<int>(4.3f * r), logoCy,
                  static_cast<int>(1.25f * r), txtCol, FontKind::UiSemiBold, 0, 1);

    int navX = padX + static_cast<int>(0.9f * r);
    int navW = sideW - static_cast<int>(1.8f * r);
    int navY0 = padTop + static_cast<int>(4.6f * r);
    int navH = static_cast<int>(2.95f * r);
    int navGap = static_cast<int>(0.30f * r);

    for (int i = 0; i < static_cast<int>(settingsCategories_.size()); ++i) {
        int ny = navY0 + i * (navH + navGap);
        if (ny + navH > padTop + panelH - static_cast<int>(0.5f * r)) break;
        bool active = (i == settingsCatIndex_);
        bool focused = (settingsZone_ == SettingsFocusZone::Sidebar && active);
        int drawX = focused ? (navX + 4) : navX;

        Color rowFill = active ? Color{255, 255, 255, 33} : Color{255, 255, 255, 0};
        if (active || focused) {
            ren_.fillGlassCard(drawX, ny, navW, navH, static_cast<int>(1.0f * r),
                               rowFill, {0, 0, 0, 0}, focused, ac, 0, 2);
        }
        if (active) {
            ren_.fillRect(drawX + 1, ny + static_cast<int>(0.55f * r), 3, navH - static_cast<int>(1.1f * r), ac);
        }

        Color itemCol = (active || focused) ? txtCol : mutedCol;
        int iconCx = drawX + static_cast<int>(1.75f * r);
        int iconCy = ny + navH / 2;
        ren_.drawSettingIcon(settingsCategories_[i].icon, iconCx, iconCy, static_cast<int>(1.25f * r), itemCol);
        ren_.drawText(settingsCategories_[i].name, drawX + static_cast<int>(3.4f * r), iconCy,
                      static_cast<int>(1.05f * r), itemCol, active ? FontKind::UiSemiBold : FontKind::UiRegular, 0, 1);
    }

    // Right .main.glass
    int mainX = padX + sideW + gap;
    int mainW = w - mainX - padX;
    ren_.fillGlassCard(mainX, padTop, mainW, panelH, glassRad, glassBg, glassLine, false, ac);

    // .top header
    std::string ampm, dateStr, greetStr;
    std::string clk = formatClockParts(state_.clockFormat, ampm, dateStr, greetStr);
    std::string clkFull = ampm.empty() ? clk : (clk + " " + ampm);
    ren_.drawText(settingsCategories_[settingsCatIndex_].name, mainX + static_cast<int>(1.8f * r),
                  padTop + static_cast<int>(2.35f * r), static_cast<int>(2.1f * r), txtCol, FontKind::UiSemiBold, 0, 1);
    ren_.drawText(clkFull, mainX + mainW - static_cast<int>(1.8f * r),
                  padTop + static_cast<int>(2.35f * r), static_cast<int>(1.2f * r), mutedCol, FontKind::UiRegular, 2, 1);

    // .list rows
    int listX = mainX + static_cast<int>(2.2f * r);
    int listY = padTop + static_cast<int>(4.8f * r);
    int listW = mainW - static_cast<int>(4.4f * r);
    int listH = panelH - static_cast<int>(5.8f * r);
    int rowH = static_cast<int>(4.15f * r);
    int rowGap = static_cast<int>(0.6f * r);

    if (settingsZone_ == SettingsFocusZone::Rows) {
        int focusTop = settingsRowIndex_ * (rowH + rowGap);
        int focusBot = focusTop + rowH;
        if (focusTop < static_cast<int>(settingsScrollY_)) settingsScrollY_ = static_cast<float>(focusTop);
        if (focusBot > static_cast<int>(settingsScrollY_) + listH) settingsScrollY_ = static_cast<float>(focusBot - listH);
    }

    ren_.pushClip(listX - 10, listY - 8, listW + 20, listH + 16);
    for (int i = 0; i < static_cast<int>(settingsRows_.size()); ++i) {
        const SettingRow& row = settingsRows_[i];
        int thisH = (row.type == SettingRowType::StorageBar) ? static_cast<int>(5.4f * r) : rowH;
        int ry = listY + i * (rowH + rowGap) - static_cast<int>(settingsScrollY_);
        if (ry + thisH < listY || ry > listY + listH) continue;

        bool focused = (settingsZone_ == SettingsFocusZone::Rows && settingsRowIndex_ == i);
        Color rFill = focused ? Color{255, 255, 255, 43} : Color{255, 255, 255, 15};
        Color rBorder{255, 255, 255, 18};
        ren_.fillGlassCard(listX, ry, listW, thisH, static_cast<int>(1.1f * r), rFill, rBorder, focused, ac, 1, 2);

        if (row.type == SettingRowType::StorageBar) {
            int padL = listX + static_cast<int>(1.3f * r);
            ren_.drawText(row.label, padL, ry + static_cast<int>(1.15f * r), static_cast<int>(1.1f * r), txtCol, FontKind::UiSemiBold, 0, 1);
            ren_.drawText(row.description, padL, ry + static_cast<int>(2.3f * r), static_cast<int>(0.85f * r), mutedCol, FontKind::UiRegular, 0, 1);
            int barW = listW - static_cast<int>(2.6f * r);
            int barH = static_cast<int>(1.0f * r);
            int barY = ry + static_cast<int>(3.05f * r);
            ren_.fillRoundedRect(padL, barY, barW, barH, barH / 2, {255, 255, 255, 31});
            int w1 = static_cast<int>(barW * 0.30f);
            int w2 = static_cast<int>(barW * 0.06f);
            int w3 = static_cast<int>(barW * 0.025f);
            ren_.fillRoundedRect(padL, barY, w1 + w2 + w3, barH, barH / 2, {184, 140, 255, 255});
            ren_.fillRoundedRect(padL, barY, w1 + w2, barH, barH / 2, {53, 224, 192, 255});
            ren_.fillRoundedRect(padL, barY, w1, barH, barH / 2, ac);
            ren_.drawText(row.valueText, padL, ry + static_cast<int>(4.65f * r), static_cast<int>(0.82f * r), mutedCol, FontKind::UiRegular, 0, 1);
            continue;
        }

        int txX = listX + static_cast<int>(1.3f * r);
        if (row.icon != SettingIcon::None) {
            ren_.drawSettingIcon(row.icon, txX + static_cast<int>(1.0f * r), ry + thisH / 2, static_cast<int>(1.4f * r), txtCol);
            txX += static_cast<int>(2.9f * r);
        }

        Color lblCol = row.danger ? Color{255, 122, 138, 255} : txtCol;
        if (row.description.empty()) {
            ren_.drawText(row.label, txX, ry + thisH / 2, static_cast<int>(1.1f * r), lblCol,
                          FontKind::UiSemiBold, 0, 1, listW - static_cast<int>(18 * r));
        } else {
            ren_.drawText(row.label, txX, ry + static_cast<int>(1.45f * r), static_cast<int>(1.1f * r), lblCol,
                          FontKind::UiSemiBold, 0, 1, listW - static_cast<int>(18 * r));
            ren_.drawText(row.description, txX, ry + static_cast<int>(2.85f * r), static_cast<int>(0.85f * r), mutedCol,
                          FontKind::UiRegular, 0, 1, listW - static_cast<int>(18 * r));
        }

        int rightX = listX + listW - static_cast<int>(1.3f * r);
        int midY = ry + thisH / 2;

        if (row.type == SettingRowType::Toggle && row.boolPtr) {
            bool on = *row.boolPtr;
            int swW = static_cast<int>(3.5f * r);
            int swH = static_cast<int>(2.0f * r);
            ren_.fillRoundedRect(rightX - swW, midY - swH / 2, swW, swH, swH / 2, on ? ac : Color{255, 255, 255, 46});
            int knobR = static_cast<int>(0.8f * r);
            int knobX = on ? (rightX - static_cast<int>(1.0f * r)) : (rightX - swW + static_cast<int>(1.0f * r));
            ren_.fillCircle(knobX, midY, knobR, {255, 255, 255, 255});
        } else if (row.type == SettingRowType::Slider && row.intPtr) {
            int val = *row.intPtr;
            int valW = static_cast<int>(3.0f * r);
            int slW = static_cast<int>(14.0f * r);
            int slH = static_cast<int>(0.7f * r);
            int slX = rightX - valW - slW;
            ren_.fillRoundedRect(slX, midY - slH / 2, slW, slH, slH / 2, {255, 255, 255, 46});
            int fillW = std::max(slH, (slW * val) / 100);
            ren_.fillGradientRoundedRect(slX, midY - slH / 2, fillW, slH, slH / 2,
                                         {{0.0f, ac}, {1.0f, {53, 224, 192, 255}}}, 90.0f);
            ren_.fillCircle(slX + fillW, midY, static_cast<int>(0.65f * r), {255, 255, 255, 255});
            ren_.drawText(std::to_string(val), rightX, midY, static_cast<int>(1.0f * r), mutedCol, FontKind::UiRegular, 2, 1);
        } else if (row.type == SettingRowType::Option && row.strPtr) {
            int emW = std::max(static_cast<int>(7.0f * r), ren_.measureTextWidth(*row.strPtr, static_cast<int>(1.0f * r)) + static_cast<int>(1.8f * r));
            int emH = static_cast<int>(2.1f * r);
            int arrowW = static_cast<int>(1.4f * r);
            ren_.drawText("›", rightX, midY, static_cast<int>(1.4f * r), mutedCol, FontKind::UiRegular, 2, 1);
            int emX = rightX - arrowW - emW;
            ren_.fillRoundedRect(emX, midY - emH / 2, emW, emH, static_cast<int>(0.8f * r), {255, 255, 255, 31});
            ren_.drawText(*row.strPtr, emX + emW / 2, midY, static_cast<int>(1.0f * r), txtCol, FontKind::UiRegular, 1, 1);
            ren_.drawText("‹", emX - static_cast<int>(0.7f * r), midY, static_cast<int>(1.4f * r), mutedCol, FontKind::UiRegular, 2, 1);
        } else if (row.type == SettingRowType::NetworkItem) {
            if (row.connecting) {
                ren_.drawConicRing(rightX - static_cast<int>(5.2f * r), midY, static_cast<int>(0.55f * r),
                                   static_cast<int>(0.38f * r), spinTime_ * 450.0f, ac);
                ren_.drawText("Connecting", rightX, midY, static_cast<int>(0.9f * r), mutedCol, FontKind::UiRegular, 2, 1);
            } else if (row.connected) {
                ren_.drawText("✓ Connected", rightX, midY, static_cast<int>(0.9f * r), {53, 224, 192, 255}, FontKind::UiSemiBold, 2, 1);
            } else if (row.signalStrength > 0) {
                int barW = 4;
                int gapB = 2;
                int maxH = static_cast<int>(1.1f * r);
                for (int b = 1; b <= 4; ++b) {
                    int bh = (maxH * b) / 4;
                    int bx = rightX - (4 - b) * (barW + gapB) - barW;
                    Color bc = (b <= row.signalStrength) ? txtCol : Color{255, 255, 255, 64};
                    ren_.fillRoundedRect(bx, midY + maxH / 2 - bh, barW, bh, 2, bc);
                }
            } else {
                ren_.drawText("Tap to pair", rightX, midY, static_cast<int>(0.9f * r), mutedCol, FontKind::UiRegular, 2, 1);
            }
        } else if (row.type == SettingRowType::WallpaperItem) {
            ren_.drawText(row.valueText, rightX, midY, static_cast<int>(0.95f * r),
                          row.connected ? Color{53, 224, 192, 255} : mutedCol,
                          row.connected ? FontKind::UiSemiBold : FontKind::UiRegular, 2, 1);
        } else if (row.type == SettingRowType::Info) {
            ren_.drawText(row.valueText, rightX, midY, static_cast<int>(1.0f * r), mutedCol, FontKind::UiRegular, 2, 1);
        } else {
            Color vCol = row.danger ? Color{255, 122, 138, 255} : mutedCol;
            ren_.drawText(row.valueText.empty() ? "›" : row.valueText, rightX, midY,
                          static_cast<int>(row.valueText.size() > 2 ? 1.0f * r : 1.4f * r),
                          vCol, FontKind::UiRegular, 2, 1);
        }
    }
    ren_.popClip();

    // .hint: bottom:.9rem; font-size:.85rem
    ren_.drawText("Arrow keys to move · Enter to select · Esc to go back · or just tap",
                  w / 2, h - static_cast<int>(1.4f * r), static_cast<int>(0.85f * r), mutedCol, FontKind::UiRegular, 1, 1);
}

void TVOSApp::renderStoreWindow() {
    float r = ren_.rem(textZoom());
    int w = ren_.width();
    int h = ren_.height();
    Color ac = accentColor();
    Color txtCol{243, 245, 255, 255};
    Color mutedCol{154, 164, 200, 255};

    // #win: backdrop rgba(3,5,12,.4) + padding: 2.6rem 4rem
    ren_.fillRect(0, 0, w, h, {3, 5, 12, 150});
    int winX = static_cast<int>(4.0f * r);
    int winY = static_cast<int>(2.6f * r);
    int winW = w - winX * 2;
    int winH = h - winY * 2;
    ren_.fillGlassCard(winX, winY, winW, winH, static_cast<int>(1.6f * r),
                       {18, 22, 36, 220}, {255, 255, 255, 41}, false, ac);

    int innerX = winX + static_cast<int>(1.6f * r);
    int innerW = winW - static_cast<int>(3.2f * r);
    int hdrY = winY + static_cast<int>(2.2f * r);

    ren_.drawText("Store", innerX, hdrY, static_cast<int>(1.7f * r), txtCol, FontKind::UiSemiBold, 0, 1);

    // Search bar + Close · Esc (.wx)
    int wxW = static_cast<int>(7.8f * r);
    int wxH = static_cast<int>(2.2f * r);
    int wxX = innerX + innerW - wxW;
    ren_.fillGlassCard(wxX, hdrY - wxH / 2, wxW, wxH, static_cast<int>(1.0f * r),
                       {255, 255, 255, 26}, {255, 255, 255, 41}, false, ac);
    ren_.drawText("Close · Esc", wxX + wxW / 2, hdrY, static_cast<int>(0.95f * r), txtCol, FontKind::UiRegular, 1, 1);

    int sbW = static_cast<int>(18.0f * r);
    int sbX = wxX - sbW - static_cast<int>(1.0f * r);
    ren_.fillGlassCard(sbX, hdrY - wxH / 2, sbW, wxH, static_cast<int>(0.9f * r),
                       {255, 255, 255, 18}, {255, 255, 255, 36}, storeSearchFocused_, ac);
    std::string sbTxt = storeSearchQuery_.empty()
        ? (storeSearchFocused_ ? "Type package name…" : "Search Store / APT (/ key)…")
        : (storeSearchQuery_ + (storeSearchFocused_ ? "_" : ""));
    ren_.drawText(sbTxt, sbX + static_cast<int>(0.8f * r), hdrY, static_cast<int>(0.9f * r),
                  storeSearchQuery_.empty() ? mutedCol : txtCol, FontKind::UiRegular, 0, 1, sbW - static_cast<int>(1.4f * r));

    // .grid: 4-column card layout matching HTML minmax(15rem, 1fr)
    int gridY = winY + static_cast<int>(4.5f * r);
    int gridH = winH - static_cast<int>(5.8f * r);
    int cols = 4;
    int gap = static_cast<int>(1.0f * r);
    int cardW = (innerW - gap * (cols - 1)) / cols;
    int cardH = static_cast<int>(4.8f * r);

    int curRow = storeIndex_ / cols;
    int maxRowsVis = std::max(1, gridH / (cardH + gap));
    if (curRow < storeScrollRow_) storeScrollRow_ = curRow;
    if (curRow >= storeScrollRow_ + maxRowsVis) storeScrollRow_ = curRow - maxRowsVis + 1;

    ren_.pushClip(innerX - 8, gridY - 8, innerW + 16, gridH + 16);
    int startIdx = storeScrollRow_ * cols;
    for (int i = startIdx; i < static_cast<int>(storeCatalog_.size()); ++i) {
        int local = i - startIdx;
        int row = local / cols;
        int col = local % cols;
        if (row >= maxRowsVis + 1) break;

        int cx = innerX + col * (cardW + gap);
        int cy = gridY + row * (cardH + gap);
        const StorePackage& pkg = storeCatalog_[i];
        bool focused = (!storeSearchFocused_ && i == storeIndex_);

        ren_.fillGlassCard(cx, cy, cardW, cardH, static_cast<int>(1.1f * r),
                           focused ? Color{255, 255, 255, 43} : Color{255, 255, 255, 18},
                           {255, 255, 255, 20}, focused, ac, 1, 2);

        ren_.drawSettingIcon(pkg.icon, cx + static_cast<int>(1.8f * r), cy + cardH / 2, static_cast<int>(1.5f * r), txtCol);
        int txtX = cx + static_cast<int>(3.4f * r);
        ren_.drawText(pkg.name, txtX, cy + static_cast<int>(1.65f * r), static_cast<int>(1.05f * r),
                      txtCol, FontKind::UiSemiBold, 0, 1, cardW - static_cast<int>(9.6f * r));
        ren_.drawText(pkg.summary, txtX, cy + static_cast<int>(3.05f * r), static_cast<int>(0.82f * r),
                      mutedCol, FontKind::UiRegular, 0, 1, cardW - static_cast<int>(9.6f * r));

        std::string pill = pkg.installing ? "Installing…" : (pkg.installed ? "Installed" : "Install");
        int pw = static_cast<int>(5.2f * r);
        int ph = static_cast<int>(1.9f * r);
        int px = cx + cardW - static_cast<int>(1.0f * r) - pw;
        int py = cy + (cardH - ph) / 2;
        Color pBg = pkg.installed ? Color{255, 255, 255, 36} : ac;
        Color pTx = pkg.installed ? txtCol : Color{6, 16, 31, 255};
        ren_.fillRoundedRect(px, py, pw, ph, static_cast<int>(0.8f * r), pBg);
        ren_.drawText(pill, px + pw / 2, py + ph / 2, static_cast<int>(0.9f * r), pTx, FontKind::UiSemiBold, 1, 1);
    }
    ren_.popClip();
}

void TVOSApp::renderTerminalWindow() {
    float r = ren_.rem(textZoom());
    int w = ren_.width();
    int h = ren_.height();
    Color ac = accentColor();
    Color txtCol{243, 245, 255, 255};

    ren_.fillRect(0, 0, w, h, {3, 5, 12, 150});
    int winX = static_cast<int>(4.0f * r);
    int winY = static_cast<int>(2.6f * r);
    int winW = w - winX * 2;
    int winH = h - winY * 2;
    ren_.fillGlassCard(winX, winY, winW, winH, static_cast<int>(1.6f * r),
                       {18, 22, 36, 225}, {255, 255, 255, 41}, false, ac);

    int innerX = winX + static_cast<int>(1.6f * r);
    int innerW = winW - static_cast<int>(3.2f * r);
    int hdrY = winY + static_cast<int>(2.2f * r);

    ren_.drawText("Terminal", innerX, hdrY, static_cast<int>(1.7f * r), txtCol, FontKind::UiSemiBold, 0, 1);
    int wxW = static_cast<int>(7.8f * r);
    int wxH = static_cast<int>(2.2f * r);
    int wxX = innerX + innerW - wxW;
    ren_.fillGlassCard(wxX, hdrY - wxH / 2, wxW, wxH, static_cast<int>(1.0f * r),
                       {255, 255, 255, 26}, {255, 255, 255, 41}, false, ac);
    ren_.drawText("Close · Esc", wxX + wxW / 2, hdrY, static_cast<int>(0.95f * r), txtCol, FontKind::UiRegular, 1, 1);

    // #tm dark box: background rgba(0,0,0,.5); border-radius 1rem; padding 1rem 1.2rem
    int tmX = innerX;
    int tmY = winY + static_cast<int>(4.2f * r);
    int tmW = innerW;
    int tmH = winH - static_cast<int>(5.4f * r);
    ren_.fillRoundedRect(tmX, tmY, tmW, tmH, static_cast<int>(1.0f * r), {0, 0, 0, 145});

    int padIn = static_cast<int>(1.2f * r);
    int fontPx = static_cast<int>(0.95f * r);
    int lineH = static_cast<int>(fontPx * 1.5f);
    int availH = tmH - padIn * 2 - lineH;
    int maxVis = std::max(1, availH / lineH);

    int total = static_cast<int>(termLines_.size());
    int endIdx = std::max(0, total - termScrollOffset_);
    int startIdx = std::max(0, endIdx - maxVis);

    int curY = tmY + padIn;
    for (int i = startIdx; i < endIdx; ++i) {
        Color lc = (termLines_[i].rfind("tv@tvos:~$", 0) == 0) ? Color{76, 255, 154, 255} : Color{214, 255, 230, 255};
        ren_.drawText(termLines_[i], tmX + padIn, curY, fontPx, lc, FontKind::Mono, 0, 0, tmW - padIn * 2);
        curY += lineH;
    }

    std::string prompt = "tv@tvos:~$ ";
    ren_.drawText(prompt, tmX + padIn, curY, fontPx, {76, 255, 154, 255}, FontKind::Mono, 0, 0);
    int pw = ren_.measureTextWidth(prompt, fontPx, FontKind::Mono);
    ren_.drawText(termInput_ + "_", tmX + padIn + pw, curY, fontPx, {214, 255, 230, 255}, FontKind::Mono, 0, 0);
}

void TVOSApp::renderFilesWindow() {
    float r = ren_.rem(textZoom());
    int w = ren_.width();
    int h = ren_.height();
    Color ac = accentColor();
    Color txtCol{243, 245, 255, 255};
    Color mutedCol{154, 164, 200, 255};

    ren_.fillRect(0, 0, w, h, {3, 5, 12, 150});
    int winX = static_cast<int>(4.0f * r);
    int winY = static_cast<int>(2.6f * r);
    int winW = w - winX * 2;
    int winH = h - winY * 2;
    ren_.fillGlassCard(winX, winY, winW, winH, static_cast<int>(1.6f * r),
                       {18, 22, 36, 225}, {255, 255, 255, 41}, false, ac);

    int innerX = winX + static_cast<int>(1.6f * r);
    int innerW = winW - static_cast<int>(3.2f * r);
    int hdrY = winY + static_cast<int>(2.2f * r);
    ren_.drawText("Files — " + filesCwd_, innerX, hdrY, static_cast<int>(1.35f * r), txtCol, FontKind::UiSemiBold, 0, 1, innerW - static_cast<int>(9 * r));

    int wxW = static_cast<int>(7.8f * r);
    int wxH = static_cast<int>(2.2f * r);
    int wxX = innerX + innerW - wxW;
    ren_.fillGlassCard(wxX, hdrY - wxH / 2, wxW, wxH, static_cast<int>(1.0f * r),
                       {255, 255, 255, 26}, {255, 255, 255, 41}, false, ac);
    ren_.drawText("Close · Esc", wxX + wxW / 2, hdrY, static_cast<int>(0.95f * r), txtCol, FontKind::UiRegular, 1, 1);

    int listY = winY + static_cast<int>(4.3f * r);
    int listH = winH - static_cast<int>(5.4f * r);
    int rowH = static_cast<int>(3.0f * r);
    int rowGap = static_cast<int>(0.5f * r);
    int maxVis = std::max(1, listH / (rowH + rowGap));
    if (filesIndex_ < filesScroll_) filesScroll_ = filesIndex_;
    if (filesIndex_ >= filesScroll_ + maxVis) filesScroll_ = filesIndex_ - maxVis + 1;

    for (int i = filesScroll_; i < static_cast<int>(fileItems_.size()) && i < filesScroll_ + maxVis; ++i) {
        int ry = listY + (i - filesScroll_) * (rowH + rowGap);
        const auto& item = fileItems_[i];
        bool focused = (i == filesIndex_);
        ren_.fillGlassCard(innerX, ry, innerW, rowH, static_cast<int>(0.9f * r),
                           focused ? Color{255, 255, 255, 40} : Color{255, 255, 255, 16},
                           {255, 255, 255, 24}, focused, ac);
        std::string tag = item.isDir ? "[DIR]" : (isImagePath(item.fullPath) ? "[IMG · Set Wallpaper]" : "[FILE]");
        Color tc = item.isDir ? Color{255, 184, 77, 255} : (isImagePath(item.fullPath) ? Color{53, 224, 192, 255} : mutedCol);
        ren_.drawText(tag, innerX + static_cast<int>(1.0f * r), ry + rowH / 2, static_cast<int>(0.85f * r), tc, FontKind::Mono, 0, 1);
        ren_.drawText(item.name, innerX + static_cast<int>(13.0f * r), ry + rowH / 2, static_cast<int>(1.0f * r), txtCol, FontKind::UiRegular, 0, 1, innerW - static_cast<int>(19 * r));
        if (!item.isDir) {
            ren_.drawText(formatBytes(item.sizeBytes), innerX + innerW - static_cast<int>(1.0f * r), ry + rowH / 2, static_cast<int>(0.85f * r), mutedCol, FontKind::Mono, 2, 1);
        }
    }
}

void TVOSApp::renderModal() {
    float r = ren_.rem(textZoom());
    int w = ren_.width();
    int h = ren_.height();
    Color ac = accentColor();

    ren_.fillRect(0, 0, w, h, {3, 5, 12, 160});
    int mw = static_cast<int>(26.0f * r);
    int mh = static_cast<int>(11.0f * r);
    int mx = (w - mw) / 2;
    int my = (h - mh) / 2;

    ren_.fillGlassCard(mx, my, mw, mh, static_cast<int>(1.6f * r), {18, 22, 38, 240}, {255, 255, 255, 45}, false, ac);
    ren_.drawText(modalQuestion_, mx + mw / 2, my + static_cast<int>(3.1f * r), static_cast<int>(1.15f * r),
                  {243, 245, 255, 255}, FontKind::UiRegular, 1, 1, mw - static_cast<int>(3.0f * r));

    int btnW = static_cast<int>(8.5f * r);
    int btnH = static_cast<int>(2.8f * r);
    int btnY = my + mh - static_cast<int>(4.5f * r);
    int cX = mx + mw / 2 - btnW - static_cast<int>(0.5f * r);
    int kX = mx + mw / 2 + static_cast<int>(0.5f * r);

    ren_.fillGlassCard(cX, btnY, btnW, btnH, static_cast<int>(1.0f * r),
                       modalBtnIndex_ == 0 ? Color{255, 255, 255, 51} : Color{255, 255, 255, 26},
                       {255, 255, 255, 41}, modalBtnIndex_ == 0, ac);
    ren_.drawText("Cancel", cX + btnW / 2, btnY + btnH / 2, static_cast<int>(1.0f * r), {243, 245, 255, 255}, FontKind::UiRegular, 1, 1);

    ren_.fillGlassCard(kX, btnY, btnW, btnH, static_cast<int>(1.0f * r),
                       modalBtnIndex_ == 1 ? Color{255, 255, 255, 51} : Color{255, 255, 255, 26},
                       {255, 255, 255, 41}, modalBtnIndex_ == 1, ac);
    ren_.drawText(modalConfirmLabel_, kX + btnW / 2, btnY + btnH / 2, static_cast<int>(1.0f * r), {243, 245, 255, 255}, FontKind::UiRegular, 1, 1);
}

void TVOSApp::renderToast() {
    float r = ren_.rem(textZoom());
    int w = ren_.width();
    int h = ren_.height();
    int tw = ren_.measureTextWidth(toastMsg_, static_cast<int>(1.0f * r), FontKind::UiRegular);
    int bw = std::min(w - 80, tw + static_cast<int>(3.2f * r));
    int bh = static_cast<int>(2.8f * r);
    int bx = (w - bw) / 2;
    int by = h - static_cast<int>(4.2f * r) - bh;
    ren_.fillGlassCard(bx, by, bw, bh, static_cast<int>(2.0f * r), {18, 22, 36, 230}, {255, 255, 255, 45}, false, accentColor());
    ren_.drawText(toastMsg_, w / 2, by + bh / 2, static_cast<int>(1.0f * r), {243, 245, 255, 255}, FontKind::UiRegular, 1, 1);
}

} // namespace tvos
