#include "tv_os_app.hpp"
#include "config.hpp"
#include "platform.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <iomanip>
#include <sstream>

namespace fs = std::filesystem;

namespace tvos {

namespace {

std::string formatClock(const std::string& fmt, std::string& outAmPm, std::string& outDate) {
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
        outAmPm = "24H";
    } else {
        int h12 = tmBuf.tm_hour % 12;
        if (h12 == 0) h12 = 12;
        std::snprintf(timeBuf, sizeof(timeBuf), "%d:%02d", h12, tmBuf.tm_min);
        outAmPm = (tmBuf.tm_hour >= 12) ? "PM" : "AM";
    }
    char dateBuf[64]{};
    std::strftime(dateBuf, sizeof(dateBuf), "%a, %b %d", &tmBuf);
    outDate = dateBuf;
    return timeBuf;
}

std::string greetingForTime() {
    std::time_t now = std::time(nullptr);
    std::tm tmBuf{};
#ifdef _WIN32
    localtime_s(&tmBuf, &now);
#else
    localtime_r(&now, &tmBuf);
#endif
    if (tmBuf.tm_hour < 12) return "GOOD MORNING";
    if (tmBuf.tm_hour < 18) return "GOOD AFTERNOON";
    return "GOOD EVENING";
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

std::string trimCopy(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

std::vector<std::string> splitShellArgs(const std::string& input) {
    std::vector<std::string> out;
    std::string cur;
    bool inQuote = false;
    char quoteChar = '"';
    for (size_t i = 0; i < input.size(); ++i) {
        char c = input[i];
        if (inQuote) {
            if (c == quoteChar) {
                inQuote = false;
            } else {
                cur.push_back(c);
            }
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

} // namespace

TVOSApp::TVOSApp(Renderer& renderer) : ren_(renderer) {
    config::loadSettings(state_);

    settingsCategories_ = {
        "Network",
        "Display",
        "Wallpaper",
        "Picture",
        "Sound",
        "Apps",
        "Storage",
        "Accessibility",
        "Privacy",
        "System",
        "About"
    };

    termCwd_ = platform::getHomeDir();
    filesCwd_ = platform::getHomeDir();

    appendTerminalLine("TVosSapp Native C++ Terminal  |  OS Shell + Home Bar Integration");
    appendTerminalLine("Tip: Run `addapp \"My App\" \"command\"` to pin any app to the Home Bar.");
    appendTerminalLine("Tip: Run `install <pkg>` to install from the OS package store, or `exit` to return Home.");

    rebuildWallpapers();
    applyCurrentWallpaper();
    rebuildApps();
    refreshMetrics();
    refreshStoreResults();
    buildSettingsRows();
    loadDirectory(filesCwd_);

    lastCustomAppsMTime_ = config::getCustomAppsMTime();
}

Color TVOSApp::accentColor() const {
    if (state_.accent == "Emerald") return {53, 224, 192, 255};
    if (state_.accent == "Violet") return {177, 60, 255, 255};
    if (state_.accent == "Rose") return {255, 90, 122, 255};
    if (state_.accent == "Amber") return {255, 189, 46, 255};
    return {124, 140, 255, 255}; // Indigo default
}

void TVOSApp::rebuildWallpapers() {
    wallpapers_.clear();
    wallpapers_.push_back({"emerald_aurora", "Emerald Aurora", "", true, {11, 26, 18, 255}, {59, 76, 255, 255}, {22, 199, 176, 255}});
    wallpapers_.push_back({"midnight_indigo", "Midnight Indigo", "", true, {6, 8, 19, 255}, {92, 108, 255, 255}, {177, 60, 255, 255}});
    wallpapers_.push_back({"crimson_nebula", "Crimson Nebula", "", true, {20, 8, 16, 255}, {229, 45, 86, 255}, {118, 56, 232, 255}});
    wallpapers_.push_back({"oceanic_teal", "Oceanic Teal", "", true, {6, 18, 26, 255}, {16, 168, 198, 255}, {44, 96, 212, 255}});
    wallpapers_.push_back({"oled_obsidian", "Pure OLED Obsidian", "", true, {3, 4, 8, 255}, {44, 52, 86, 255}, {26, 36, 60, 255}});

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
    if (state_.wallpaperId == "custom_path" && !state_.customWallpaperPath.empty()) {
        if (ren_.setImageWallpaper(state_.customWallpaperPath)) return;
    }
    for (const auto& wp : wallpapers_) {
        if (wp.id == state_.wallpaperId || wp.path == state_.wallpaperId) {
            if (wp.isProcedural) {
                ren_.setProceduralWallpaper(wp);
                return;
            } else {
                if (ren_.setImageWallpaper(wp.path)) return;
            }
        }
    }
    ren_.setProceduralWallpaper(wallpapers_.front());
}

void TVOSApp::rebuildApps() {
    apps_.clear();

    // Built-in core apps in the Home Bar
    AppEntry yt;
    yt.id = "builtin_youtube_tv";
    yt.name = "YouTube";
    yt.command = "youtube_tv";
    yt.category = "Media";
    yt.badge = "TV";
    yt.kind = AppKind::YouTubeTV;
    yt.bgTop = {255, 255, 255, 255};
    yt.bgBottom = {235, 238, 245, 255};
    yt.textColor = {15, 15, 15, 255};
    apps_.push_back(yt);

    AppEntry store;
    store.id = "builtin_store";
    store.name = "Linux & App Store";
    store.command = "internal_store";
    store.category = "Store";
#ifdef _WIN32
    store.badge = "WINGET";
    store.name = "Windows & App Store";
#else
    store.badge = "APT";
#endif
    store.kind = AppKind::Store;
    store.bgTop = {28, 128, 255, 255};
    store.bgBottom = {12, 74, 198, 255};
    apps_.push_back(store);

    AppEntry term;
    term.id = "builtin_terminal";
    term.name = "Terminal";
    term.command = "internal_terminal";
    term.category = "System";
    term.badge = "SH";
    term.kind = AppKind::Terminal;
    term.bgTop = {34, 42, 54, 255};
    term.bgBottom = {16, 20, 28, 255};
    apps_.push_back(term);

    AppEntry browser;
    browser.id = "builtin_browser";
    browser.name = "Web Browser";
    browser.command = "web_kiosk";
    browser.category = "Internet";
    browser.badge = "WEB";
    browser.kind = AppKind::Browser;
    browser.bgTop = {24, 184, 212, 255};
    browser.bgBottom = {58, 92, 245, 255};
    apps_.push_back(browser);

    AppEntry files;
    files.id = "builtin_files";
    files.name = "Files";
    files.command = "internal_files";
    files.category = "System";
    files.badge = "DIR";
    files.kind = AppKind::Files;
    files.bgTop = {248, 178, 52, 255};
    files.bgBottom = {206, 118, 18, 255};
    apps_.push_back(files);

    AppEntry music;
    music.id = "builtin_music";
    music.name = "YouTube Music";
    music.command = "https://music.youtube.com";
    music.category = "Audio";
    music.badge = "MUSIC";
    music.kind = AppKind::Music;
    music.bgTop = {255, 48, 86, 255};
    music.bgBottom = {172, 16, 52, 255};
    apps_.push_back(music);

    // Terminal-added custom apps
    auto customApps = config::loadCustomApps();
    for (auto& ca : customApps) {
        apps_.push_back(std::move(ca));
    }

    // All OS-discovered Linux (.desktop) / Windows (.lnk + core) apps
    if (state_.showAllSystemApps) {
        auto hidden = config::loadHiddenAppIds();
        auto osApps = platform::discoverInstalledApps();
        for (auto& oa : osApps) {
            if (std::find(hidden.begin(), hidden.end(), oa.id) != hidden.end()) continue;
            // Avoid duplicating exact names
            bool dup = false;
            for (const auto& existing : apps_) {
                if (existing.id == oa.id) { dup = true; break; }
            }
            if (!dup) apps_.push_back(std::move(oa));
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
    if (trimCopy(storeSearchQuery_).empty()) {
        storeCatalog_ = platform::getCuratedStoreCatalog();
    } else {
        storeCatalog_ = platform::searchStorePackages(storeSearchQuery_);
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

    std::vector<FileEntryItem> dirs;
    std::vector<FileEntryItem> files;
    for (const auto& entry : fs::directory_iterator(p, fs::directory_options::skip_permission_denied, ec)) {
        std::string name = entry.path().filename().string();
        if (name.empty() || name[0] == '.') continue;
        bool isDir = entry.is_directory(ec);
        uint64_t sz = isDir ? 0 : entry.file_size(ec);
        FileEntryItem item{name, entry.path().string(), isDir, sz};
        if (isDir) dirs.push_back(std::move(item));
        else files.push_back(std::move(item));
    }

    auto alphaSort = [](const FileEntryItem& a, const FileEntryItem& b) {
        return a.name < b.name;
    };
    std::sort(dirs.begin(), dirs.end(), alphaSort);
    std::sort(files.begin(), files.end(), alphaSort);
    entries.insert(entries.end(), dirs.begin(), dirs.end());
    entries.insert(entries.end(), files.begin(), files.end());

    fileItems_ = std::move(entries);
    filesIndex_ = 0;
    filesScroll_ = 0;
}

void TVOSApp::buildSettingsRows() {
    settingsRows_.clear();
    const std::string& cat = settingsCategories_[settingsCatIndex_];

    if (cat == "Network") {
        SettingRow wifiToggle;
        wifiToggle.type = SettingRowType::Toggle;
        wifiToggle.label = "Wi-Fi";
        wifiToggle.description = metrics_.wifiConnected ? ("Connected to " + metrics_.wifiSsid) : "Enable wireless networking";
        wifiToggle.boolPtr = &state_.wifi;
        settingsRows_.push_back(wifiToggle);

        SettingRow ipInfo;
        ipInfo.type = SettingRowType::Info;
        ipInfo.label = "IP Address";
        ipInfo.description = "Active interface address";
        ipInfo.valueText = metrics_.ipAddress.empty() ? "127.0.0.1" : metrics_.ipAddress;
        settingsRows_.push_back(ipInfo);

        auto nets = platform::scanWifiNetworks();
        for (const auto& n : nets) {
            SettingRow netRow;
            netRow.type = SettingRowType::NetworkItem;
            netRow.label = n.first;
            netRow.description = (n.second == "Connected") ? "Active Wi-Fi Network" : "Available Network";
            netRow.valueText = n.second;
            netRow.connected = (n.second == "Connected" || n.first == metrics_.wifiSsid);
            netRow.signalStrength = 4;
            netRow.onAction = [this, ssid = n.first]() {
                state_.connectedWifi = ssid;
                config::saveSettings(state_);
                showToast("Selected network: " + ssid);
            };
            settingsRows_.push_back(netRow);
        }

        SettingRow dnsRow;
        dnsRow.type = SettingRowType::Option;
        dnsRow.label = "DNS Server";
        dnsRow.description = "Name resolution mode";
        dnsRow.strPtr = &state_.dns;
        dnsRow.options = {"Automatic", "1.1.1.1 (Cloudflare)", "8.8.8.8 (Google)", "9.9.9.9 (Quad9)"};
        settingsRows_.push_back(dnsRow);
    } else if (cat == "Display") {
        SettingRow wpShortcut;
        wpShortcut.type = SettingRowType::Action;
        wpShortcut.label = "Wallpaper & Background";
        wpShortcut.description = "Choose aurora themes or local images from ~/Pictures";
        wpShortcut.valueText = "Open";
        wpShortcut.onAction = [this]() {
            settingsCatIndex_ = 2; // Wallpaper tab
            settingsRowIndex_ = 0;
            settingsScrollY_ = 0.0f;
            buildSettingsRows();
        };
        settingsRows_.push_back(wpShortcut);

        SettingRow resRow;
        resRow.type = SettingRowType::Option;
        resRow.label = "Display Mode";
        resRow.description = "TVosSapp always launches in native borderless fullscreen";
        resRow.strPtr = &state_.resolution;
        resRow.options = {"Native Fullscreen", "3840x2160 (4K)", "1920x1080 (1080p)"};
        settingsRows_.push_back(resRow);

        SettingRow hdrRow;
        hdrRow.type = SettingRowType::Toggle;
        hdrRow.label = "HDR Vivid Tone";
        hdrRow.description = "Expanded highlight contrast";
        hdrRow.boolPtr = &state_.hdr;
        settingsRows_.push_back(hdrRow);

        SettingRow nlRow;
        nlRow.type = SettingRowType::Toggle;
        nlRow.label = "Night Light";
        nlRow.description = "Reduce blue light in dark rooms";
        nlRow.boolPtr = &state_.nightLight;
        settingsRows_.push_back(nlRow);

        SettingRow warmRow;
        warmRow.type = SettingRowType::Slider;
        warmRow.label = "Color Warmth";
        warmRow.description = "Adjust Night Light temperature";
        warmRow.intPtr = &state_.warmth;
        settingsRows_.push_back(warmRow);
    } else if (cat == "Wallpaper") {
        SettingRow rescanWp;
        rescanWp.type = SettingRowType::Action;
        rescanWp.label = "Scan Local Pictures & Backgrounds";
        rescanWp.description = "Refresh images from ~/Pictures and system wallpapers";
        rescanWp.valueText = "Rescan";
        rescanWp.onAction = [this]() {
            rebuildWallpapers();
            buildSettingsRows();
            showToast("Wallpapers refreshed (" + std::to_string(wallpapers_.size()) + ")");
        };
        settingsRows_.push_back(rescanWp);

        SettingRow pickFilesWp;
        pickFilesWp.type = SettingRowType::Action;
        pickFilesWp.label = "Pick Image from Files Browser";
        pickFilesWp.description = "Browse folders and set any PNG/JPG image as wallpaper";
        pickFilesWp.valueText = "Browse";
        pickFilesWp.onAction = [this]() {
            screen_ = ActiveScreen::Files;
            loadDirectory(filesCwd_);
            showToast("Select a JPG/PNG image and press Enter to set as Wallpaper");
        };
        settingsRows_.push_back(pickFilesWp);

        for (const auto& wp : wallpapers_) {
            SettingRow wRow;
            wRow.type = SettingRowType::WallpaperItem;
            wRow.label = wp.name;
            wRow.description = wp.isProcedural ? "Built-in Animated Aurora Theme" : wp.path;
            wRow.connected = (state_.wallpaperId == wp.id || state_.wallpaperId == wp.path);
            wRow.valueText = wRow.connected ? "Active" : "Apply";
            wRow.onAction = [this, wp]() {
                state_.wallpaperId = wp.id;
                if (!wp.isProcedural) state_.customWallpaperPath = wp.path;
                applyCurrentWallpaper();
                config::saveSettings(state_);
                buildSettingsRows();
                showToast("Wallpaper changed: " + wp.name);
            };
            settingsRows_.push_back(wRow);
        }
    } else if (cat == "Picture") {
        SettingRow mode;
        mode.type = SettingRowType::Option;
        mode.label = "Picture Mode";
        mode.description = "Color profile preset";
        mode.strPtr = &state_.pictureMode;
        mode.options = {"Standard", "Cinema", "Vivid", "Game"};
        settingsRows_.push_back(mode);

        SettingRow bright;
        bright.type = SettingRowType::Slider;
        bright.label = "Backlight Brightness";
        bright.description = "Overall panel luminance";
        bright.intPtr = &state_.brightness;
        settingsRows_.push_back(bright);

        SettingRow contrast;
        contrast.type = SettingRowType::Slider;
        contrast.label = "Contrast";
        contrast.description = "Dynamic luminance range";
        contrast.intPtr = &state_.contrast;
        settingsRows_.push_back(contrast);

        SettingRow color;
        color.type = SettingRowType::Slider;
        color.label = "Saturation";
        color.description = "Color intensity";
        color.intPtr = &state_.colorLevel;
        settingsRows_.push_back(color);
    } else if (cat == "Sound") {
        SettingRow vol;
        vol.type = SettingRowType::Slider;
        vol.label = "Master Volume";
        vol.description = "Controls OS system audio output";
        vol.intPtr = &state_.volume;
        vol.onAction = [this]() {
            platform::setSystemVolume(state_.volume);
        };
        settingsRows_.push_back(vol);

        SettingRow out;
        out.type = SettingRowType::Option;
        out.label = "Audio Output";
        out.description = "Active playback device";
        out.strPtr = &state_.soundOutput;
        out.options = {"System Audio", "HDMI eARC", "Optical Out", "Bluetooth"};
        settingsRows_.push_back(out);

        SettingRow atmos;
        atmos.type = SettingRowType::Toggle;
        atmos.label = "Spatial Audio";
        atmos.description = "Multi-channel surround simulation";
        atmos.boolPtr = &state_.dolbyAtmos;
        settingsRows_.push_back(atmos);
    } else if (cat == "Apps") {
        SettingRow showAll;
        showAll.type = SettingRowType::Toggle;
        showAll.label = "Show All OS Apps in Home Bar";
        showAll.description = "Include every installed Debian/Windows app in Home Dock";
        showAll.boolPtr = &state_.showAllSystemApps;
        showAll.onAction = [this]() {
            rebuildApps();
            showToast("Home Apps Bar updated (" + std::to_string(apps_.size()) + " apps)");
        };
        settingsRows_.push_back(showAll);

        SettingRow rescan;
        rescan.type = SettingRowType::Action;
        rescan.label = "Rescan Installed OS Apps";
        rescan.description = "Scan .desktop entries, Flatpak, Snap, Start Menu, and Terminal DB";
        rescan.valueText = "Rescan";
        rescan.onAction = [this]() {
            rebuildApps();
            buildSettingsRows();
            showToast("Discovered " + std::to_string(apps_.size()) + " apps for Home Bar");
        };
        settingsRows_.push_back(rescan);

        SettingRow openStore;
        openStore.type = SettingRowType::Action;
        openStore.label = "Open Linux / OS App Store";
        openStore.description = "Browse and install packages via APT / Winget";
        openStore.valueText = "Launch";
        openStore.onAction = [this]() {
            screen_ = ActiveScreen::Store;
            refreshStoreResults();
        };
        settingsRows_.push_back(openStore);

        SettingRow openTerm;
        openTerm.type = SettingRowType::Action;
        openTerm.label = "Add App from Terminal";
        openTerm.description = "Open built-in Terminal to run addapp \"Name\" \"cmd\"";
        openTerm.valueText = "Open Terminal";
        openTerm.onAction = [this]() {
            screen_ = ActiveScreen::Terminal;
        };
        settingsRows_.push_back(openTerm);

        auto customApps = config::loadCustomApps();
        for (const auto& ca : customApps) {
            SettingRow rem;
            rem.type = SettingRowType::Action;
            rem.label = "Terminal App: " + ca.name;
            rem.description = "Command: " + ca.command + " (Select to remove)";
            rem.valueText = "Remove";
            rem.danger = true;
            rem.onAction = [this, ca]() {
                config::removeCustomApp(ca.id);
                rebuildApps();
                buildSettingsRows();
                showToast("Removed " + ca.name + " from Home Bar");
            };
            settingsRows_.push_back(rem);
        }
    } else if (cat == "Storage") {
        SettingRow bar;
        bar.type = SettingRowType::StorageBar;
        bar.label = "Internal System Drive";
        bar.description = formatBytes(metrics_.diskUsedBytes) + " used of " + formatBytes(metrics_.diskTotalBytes) +
                          "  (" + formatBytes(metrics_.diskFreeBytes) + " free)";
        settingsRows_.push_back(bar);

        SettingRow ram;
        ram.type = SettingRowType::Info;
        ram.label = "System Memory (RAM)";
        ram.description = "Physical memory usage";
        ram.valueText = std::to_string(metrics_.ramUsedMB) + " / " + std::to_string(metrics_.ramTotalMB) + " MB";
        settingsRows_.push_back(ram);

        SettingRow openFiles;
        openFiles.type = SettingRowType::Action;
        openFiles.label = "Open File Manager";
        openFiles.description = "Browse home directory and local media";
        openFiles.valueText = "Open";
        openFiles.onAction = [this]() {
            screen_ = ActiveScreen::Files;
            loadDirectory(filesCwd_);
        };
        settingsRows_.push_back(openFiles);
    } else if (cat == "Accessibility") {
        SettingRow accent;
        accent.type = SettingRowType::Option;
        accent.label = "Accent Theme";
        accent.description = "Focus ring and UI highlight color";
        accent.strPtr = &state_.accent;
        accent.options = {"Indigo", "Emerald", "Violet", "Rose", "Amber"};
        settingsRows_.push_back(accent);

        SettingRow hc;
        hc.type = SettingRowType::Toggle;
        hc.label = "High Contrast Cards";
        hc.description = "Darker glass panels for higher legibility";
        hc.boolPtr = &state_.highContrast;
        settingsRows_.push_back(hc);

        SettingRow rm;
        rm.type = SettingRowType::Toggle;
        rm.label = "Reduce Motion";
        rm.description = "Snap transitions immediately";
        rm.boolPtr = &state_.reduceMotion;
        settingsRows_.push_back(rm);
    } else if (cat == "Privacy") {
        SettingRow mic;
        mic.type = SettingRowType::Toggle;
        mic.label = "Voice Microphone Access";
        mic.description = "Allow installed apps to access microphone";
        mic.boolPtr = &state_.mic;
        settingsRows_.push_back(mic);

        SettingRow cam;
        cam.type = SettingRowType::Toggle;
        cam.label = "Camera Access";
        cam.description = "Allow webcam permissions";
        cam.boolPtr = &state_.camera;
        settingsRows_.push_back(cam);

        SettingRow ads;
        ads.type = SettingRowType::Toggle;
        ads.label = "Telemetry & Usage Diagnostics";
        ads.description = "Keep everything strictly local on device";
        ads.boolPtr = &state_.usageData;
        settingsRows_.push_back(ads);
    } else if (cat == "System") {
        SettingRow clkFmt;
        clkFmt.type = SettingRowType::Option;
        clkFmt.label = "Clock Format";
        clkFmt.description = "Home screen clock display";
        clkFmt.strPtr = &state_.clockFormat;
        clkFmt.options = {"12-hour", "24-hour"};
        settingsRows_.push_back(clkFmt);

        SettingRow lang;
        lang.type = SettingRowType::Option;
        lang.label = "Language";
        lang.description = "System display language";
        lang.strPtr = &state_.language;
        lang.options = {"English", "Deutsch", "Français", "Español", "日本語"};
        settingsRows_.push_back(lang);

        SettingRow rescan;
        rescan.type = SettingRowType::Action;
        rescan.label = "Reload Apps & Configuration";
        rescan.description = "Rescan OS apps, wallpapers, and settings";
        rescan.valueText = "Reload";
        rescan.onAction = [this]() {
            rebuildWallpapers();
            rebuildApps();
            refreshMetrics();
            showToast("System reloaded (" + std::to_string(apps_.size()) + " apps)");
        };
        settingsRows_.push_back(rescan);

        // THE ONLY WAY TO CLOSE THE APP
        SettingRow closeApp;
        closeApp.type = SettingRowType::Action;
        closeApp.label = "Close app";
        closeApp.description = "Exit TVosSapp fullscreen launcher and return to desktop";
        closeApp.valueText = "Close";
        closeApp.danger = true;
        closeApp.onAction = [this]() {
            showConfirmModal(
                "Close TVosSapp?",
                "TVosSapp runs in full-screen mode. Close the application now?",
                "Close app",
                [this]() {
                    config::saveSettings(state_);
                    quitConfirmed_ = true;
                }
            );
        };
        settingsRows_.push_back(closeApp);
    } else if (cat == "About") {
        SettingRow ver;
        ver.type = SettingRowType::Info;
        ver.label = "TVosSapp Native C++20";
        ver.description = "Pure C++ SDL2 Fullscreen TV Launcher (No HTML)";
        ver.valueText = "v1.0.0";
        settingsRows_.push_back(ver);

        SettingRow osRow;
        osRow.type = SettingRowType::Info;
        osRow.label = "Host Operating System";
        osRow.description = "Detected platform kernel & distribution";
        osRow.valueText = metrics_.osName + " (" + metrics_.arch + ")";
        settingsRows_.push_back(osRow);

        SettingRow hostRow;
        hostRow.type = SettingRowType::Info;
        hostRow.label = "Device Hostname";
        hostRow.description = "Local machine name";
        hostRow.valueText = metrics_.hostname;
        settingsRows_.push_back(hostRow);

        SettingRow appsCount;
        appsCount.type = SettingRowType::Info;
        appsCount.label = "Home Bar Apps Connected";
        appsCount.description = "OS + Terminal + Core apps";
        appsCount.valueText = std::to_string(apps_.size()) + " apps";
        settingsRows_.push_back(appsCount);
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
    if (key == SDLK_LEFT || key == SDLK_RIGHT || key == SDLK_TAB) {
        modalBtnIndex_ = 1 - modalBtnIndex_;
    } else if (key == SDLK_ESCAPE || key == SDLK_BACKSPACE) {
        modalOpen_ = false;
    } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_SPACE) {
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
        } else if (!apps_.empty()) {
            dockIndex_ = (dockIndex_ - 1 + static_cast<int>(apps_.size())) % static_cast<int>(apps_.size());
        }
    } else if (key == SDLK_RIGHT) {
        if (homeZone_ == HomeZone::TopBar) {
            topBtnIndex_ = std::min(2, topBtnIndex_ + 1);
        } else if (!apps_.empty()) {
            dockIndex_ = (dockIndex_ + 1) % static_cast<int>(apps_.size());
        }
    } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_SPACE) {
        activateHomeSelection();
    } else if (key == SDLK_ESCAPE) {
        // Fullscreen-only enforcement: Esc NEVER exits the app!
        showToast("Close only available via Settings -> System -> Close app");
    }
}

void TVOSApp::activateHomeSelection() {
    if (homeZone_ == HomeZone::TopBar) {
        screen_ = ActiveScreen::Settings;
        settingsZone_ = SettingsFocusZone::Sidebar;
        settingsRowIndex_ = 0;
        settingsScrollY_ = 0.0f;
        if (topBtnIndex_ == 0) settingsCatIndex_ = 6;      // Storage
        else if (topBtnIndex_ == 1) settingsCatIndex_ = 0; // Network
        else settingsCatIndex_ = 2;                        // Wallpaper / Settings
        buildSettingsRows();
        return;
    }
    if (dockIndex_ >= 0 && dockIndex_ < static_cast<int>(apps_.size())) {
        launchSelectedApp(apps_[dockIndex_]);
    }
}

void TVOSApp::launchSelectedApp(const AppEntry& app) {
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
        if (platform::launchYouTubeTV(err)) {
            showToast("Launching YouTube TV Mode (Fullscreen Bezel-Free)...");
        } else {
            showToast(err);
        }
        return;
    }

    if (platform::launchApp(app, err)) {
        showToast("Launched " + app.name);
    } else {
        showToast("Failed to launch " + app.name + ": " + err);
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
            settingsCatIndex_ = (settingsCatIndex_ - 1 + static_cast<int>(settingsCategories_.size())) %
                                static_cast<int>(settingsCategories_.size());
            settingsRowIndex_ = 0;
            settingsScrollY_ = 0.0f;
            buildSettingsRows();
        } else if (key == SDLK_DOWN) {
            settingsCatIndex_ = (settingsCatIndex_ + 1) % static_cast<int>(settingsCategories_.size());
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

    // Rows zone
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
        if (row.type == SettingRowType::Slider || row.type == SettingRowType::Option) {
            activateSettingsRow(row, -1);
        } else {
            settingsZone_ = SettingsFocusZone::Sidebar;
        }
    } else if (key == SDLK_RIGHT) {
        if (row.type == SettingRowType::Slider || row.type == SettingRowType::Option) {
            activateSettingsRow(row, +1);
        }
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
        if (storeSearchFocused_) {
            storeSearchFocused_ = false;
        } else {
            screen_ = ActiveScreen::Home;
        }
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

    const int cols = 3;
    const int n = static_cast<int>(storeCatalog_.size());
    if (key == SDLK_UP) {
        if (storeIndex_ < cols) {
            storeSearchFocused_ = true;
        } else {
            storeIndex_ = std::max(0, storeIndex_ - cols);
        }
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
        AppEntry temp;
        temp.name = pkg.name;
        temp.command = pkg.launchCmd.empty() ? pkg.id : pkg.launchCmd;
        temp.kind = AppKind::NativeOS;
        std::string err;
        if (platform::launchApp(temp, err)) {
            showToast("Launching " + pkg.name);
        } else {
            showToast("Installed: " + pkg.id + " (" + err + ")");
        }
        return;
    }

    storeStatusMsg_ = "Installing " + pkg.name + " (" + pkg.id + ")...";
    render();
    std::string log;
    bool ok = platform::installStorePackage(pkg.id, log);
    if (ok) {
        pkg.installed = true;
        // Also pin to custom apps if desktop file didn't register a matching command
        config::addCustomApp(pkg.name, pkg.launchCmd.empty() ? pkg.id : pkg.launchCmd, pkg.badge);
        rebuildApps();
        storeStatusMsg_ = "Installed " + pkg.name + " and added to Home Apps Bar.";
        showToast("Installed " + pkg.name + " -> Home Bar");
    } else {
        storeStatusMsg_ = "Install failed for " + pkg.id + ": " + trimCopy(log);
        showToast("Package install failed (check sudo/pkexec or network)");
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
            appendTerminalLine(termCwd_ + " $");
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
    if (line.empty()) {
        termLines_.push_back("");
    } else {
        while (std::getline(iss, sub)) {
            termLines_.push_back(sub);
        }
    }
    if (termLines_.size() > 600) {
        termLines_.erase(termLines_.begin(), termLines_.begin() + (termLines_.size() - 600));
    }
    termScrollOffset_ = 0;
}

void TVOSApp::executeTerminalLine(const std::string& line) {
    appendTerminalLine(termCwd_ + " $ " + line);
    auto args = splitShellArgs(line);
    if (args.empty()) return;

    const std::string& cmd = args[0];

    if (cmd == "help") {
        appendTerminalLine("Built-in TVosSapp Terminal commands:");
        appendTerminalLine("  addapp <Name> <command>   Add an app directly to the Home Apps Bar");
        appendTerminalLine("  removeapp <Name>          Remove a terminal-added app from Home Bar");
        appendTerminalLine("  install <pkg>             Install Debian APT / Windows Winget package");
        appendTerminalLine("  rescan                    Refresh all Linux/Windows apps & wallpapers");
        appendTerminalLine("  wallpaper <id_or_path>    Change Home & Settings wallpaper");
        appendTerminalLine("  youtube                   Launch YouTube in fullscreen TV mode");
        appendTerminalLine("  settings | files | clear | exit");
        return;
    }
    if (cmd == "clear") {
        termLines_.clear();
        return;
    }
    if (cmd == "exit" || cmd == "home") {
        screen_ = ActiveScreen::Home;
        return;
    }
    if (cmd == "settings") {
        screen_ = ActiveScreen::Settings;
        buildSettingsRows();
        return;
    }
    if (cmd == "files") {
        screen_ = ActiveScreen::Files;
        loadDirectory(filesCwd_);
        return;
    }
    if (cmd == "youtube") {
        std::string err;
        platform::launchYouTubeTV(err);
        appendTerminalLine(err.empty() ? "Launched YouTube TV mode." : err);
        return;
    }
    if (cmd == "rescan") {
        rebuildWallpapers();
        rebuildApps();
        appendTerminalLine("Rescanned OS apps. Total apps in Home Bar: " + std::to_string(apps_.size()));
        showToast("Home Bar refreshed (" + std::to_string(apps_.size()) + " apps)");
        return;
    }
    if (cmd == "addapp") {
        if (args.size() < 3) {
            appendTerminalLine("Usage: addapp \"App Name\" \"executable_or_command\"");
            return;
        }
        std::string appCmd;
        for (size_t i = 2; i < args.size(); ++i) {
            if (i > 2) appCmd += ' ';
            appCmd += args[i];
        }
        config::addCustomApp(args[1], appCmd, "TERM");
        rebuildApps();
        lastCustomAppsMTime_ = config::getCustomAppsMTime();
        appendTerminalLine("Added '" + args[1] + "' (" + appCmd + ") -> Home Apps Bar!");
        showToast("Added " + args[1] + " to Home Bar");
        return;
    }
    if (cmd == "removeapp") {
        if (args.size() < 2) {
            appendTerminalLine("Usage: removeapp \"App Name\"");
            return;
        }
        if (config::removeCustomApp(args[1])) {
            rebuildApps();
            appendTerminalLine("Removed '" + args[1] + "' from Home Apps Bar.");
        } else {
            appendTerminalLine("No custom app found matching '" + args[1] + "'.");
        }
        return;
    }
    if (cmd == "wallpaper") {
        if (args.size() < 2) {
            appendTerminalLine("Available built-in IDs: emerald_aurora, midnight_indigo, crimson_nebula, oceanic_teal, oled_obsidian");
            return;
        }
        if (fs::exists(args[1])) {
            state_.wallpaperId = "custom_path";
            state_.customWallpaperPath = args[1];
        } else {
            state_.wallpaperId = args[1];
        }
        rebuildWallpapers();
        applyCurrentWallpaper();
        config::saveSettings(state_);
        appendTerminalLine("Wallpaper updated to: " + args[1]);
        return;
    }
    if (cmd == "install") {
        if (args.size() < 2) {
            appendTerminalLine("Usage: install <package-name>");
            return;
        }
        appendTerminalLine("Installing package '" + args[1] + "' via OS package manager...");
        std::string log;
        bool ok = platform::installStorePackage(args[1], log);
        appendTerminalLine(log);
        if (ok) {
            config::addCustomApp(args[1], args[1], "PKG");
            rebuildApps();
            appendTerminalLine("Success! '" + args[1] + "' is now available in the Home Apps Bar.");
        }
        return;
    }

    // Run real OS shell command
    std::string newCwd;
    std::string output = platform::runShellCommand(line, termCwd_, newCwd);
    if (!newCwd.empty()) termCwd_ = newCwd;
    if (!output.empty()) appendTerminalLine(output);
}

void TVOSApp::handleFilesKey(SDL_Keycode key) {
    if (key == SDLK_ESCAPE || key == SDLK_BACKSPACE) {
        screen_ = ActiveScreen::Home;
        return;
    }
    if (fileItems_.empty()) return;

    if (key == SDLK_UP) {
        filesIndex_ = std::max(0, filesIndex_ - 1);
    } else if (key == SDLK_DOWN) {
        filesIndex_ = std::min(static_cast<int>(fileItems_.size()) - 1, filesIndex_ + 1);
    } else if (key == SDLK_LEFT) {
        fs::path p(filesCwd_);
        if (p.has_parent_path() && p.parent_path() != p) {
            loadDirectory(p.parent_path().string());
        }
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
            showToast("Opening " + item.name);
        }
    }
}

void TVOSApp::showConfirmModal(const std::string& title, const std::string& body,
                               const std::string& confirmLabel, std::function<void()> onConfirm) {
    modalOpen_ = true;
    modalTitle_ = title;
    modalBody_ = body;
    modalConfirmLabel_ = confirmLabel;
    modalBtnIndex_ = 0; // Default to Cancel for safety
    modalOnConfirm_ = std::move(onConfirm);
}

void TVOSApp::showToast(const std::string& msg) {
    toastMsg_ = msg;
    toastTimer_ = 3.2f;
}

void TVOSApp::update(float dt) {
    if (!bootDone_) {
        bootTimer_ += dt;
        if (bootTimer_ >= 1.15f) bootDone_ = true;
    }

    if (toastTimer_ > 0.0f) {
        toastTimer_ = std::max(0.0f, toastTimer_ - dt);
    }

    // Live-sync apps added from external Linux/Windows terminal via `tvos-add`
    syncPollTimer_ += dt;
    if (syncPollTimer_ >= 1.0f) {
        syncPollTimer_ = 0.0f;
        uint64_t mt = config::getCustomAppsMTime();
        if (mt != lastCustomAppsMTime_) {
            lastCustomAppsMTime_ = mt;
            rebuildApps();
            showToast("Terminal updated Home Apps Bar");
        }
    }

    metricsPollTimer_ += dt;
    if (metricsPollTimer_ >= 8.0f) {
        metricsPollTimer_ = 0.0f;
        refreshMetrics();
    }

    // Smooth horizontal dock scrolling
    float s = ren_.scale();
    int dockW = ren_.width() - static_cast<int>(154 * s);
    int cardStep = static_cast<int>((186 + 34) * s);
    int innerPad = static_cast<int>(24 * s);
    int totalDockW = innerPad * 2 + static_cast<int>(apps_.size()) * cardStep;
    int maxScroll = std::max(0, totalDockW - dockW);

    int targetCenter = dockIndex_ * cardStep + static_cast<int>(93 * s) + innerPad;
    dockTargetScrollX_ = static_cast<float>(std::clamp(targetCenter - dockW / 2, 0, maxScroll));

    if (state_.reduceMotion) {
        dockScrollX_ = dockTargetScrollX_;
    } else {
        float k = std::min(1.0f, dt * 12.0f);
        dockScrollX_ += (dockTargetScrollX_ - dockScrollX_) * k;
    }
}

void TVOSApp::render() {
    ren_.beginFrame();

    float bright01 = std::clamp(state_.brightness / 100.0f, 0.25f, 1.0f);
    ren_.renderWallpaper(bright01, state_.nightLight, state_.warmth);

    switch (screen_) {
        case ActiveScreen::Home: renderHome(); break;
        case ActiveScreen::Settings: renderSettings(); break;
        case ActiveScreen::Store: renderStore(); break;
        case ActiveScreen::Terminal: renderTerminal(); break;
        case ActiveScreen::Files: renderFiles(); break;
    }

    if (modalOpen_) renderModal();
    if (toastTimer_ > 0.0f) renderToast();
    if (!bootDone_) renderBootSplash();

    ren_.endFrame();
}

void TVOSApp::renderBootSplash() {
    float alphaF = 1.0f;
    if (bootTimer_ > 0.75f) {
        alphaF = std::max(0.0f, 1.0f - (bootTimer_ - 0.75f) / 0.4f);
    }
    uint8_t a = static_cast<uint8_t>(255 * alphaF);
    ren_.fillRect(0, 0, ren_.width(), ren_.height(), {2, 3, 10, a});
    int cx = ren_.width() / 2;
    int cy = ren_.height() / 2;
    float s = ren_.scale();
    ren_.strokeCircle(cx, cy - static_cast<int>(26 * s), static_cast<int>(38 * s), 4, {124, 140, 255, a});
    ren_.drawText("TVosSapp", cx, cy + static_cast<int>(44 * s), static_cast<int>(34 * s),
                  {243, 245, 255, a}, FontKind::Bold, 1, 1);
    ren_.drawText("Native C++ Fullscreen TV OS", cx, cy + static_cast<int>(86 * s), static_cast<int>(16 * s),
                  {154, 164, 200, a}, FontKind::Regular, 1, 1);
}

void TVOSApp::renderHome() {
    float s = ren_.scale();
    int w = ren_.width();
    int h = ren_.height();

    // Subtle readability vignette near bottom dock
    ren_.fillRect(0, h - static_cast<int>(280 * s), w, static_cast<int>(280 * s), {0, 0, 0, 120});

    // Greeting + Clock
    std::string ampm, dateStr;
    std::string clockStr = formatClock(state_.clockFormat, ampm, dateStr);
    ren_.drawText(greetingForTime(), static_cast<int>(82 * s), static_cast<int>(38 * s),
                  static_cast<int>(15 * s), {243, 245, 255, 215}, FontKind::Regular, 0, 0);

    int clkX = static_cast<int>(76 * s);
    int clkY = static_cast<int>(64 * s);
    ren_.drawText(clockStr, clkX, clkY, static_cast<int>(76 * s), {255, 255, 255, 255}, FontKind::Light, 0, 0);
    int clkW = ren_.measureTextWidth(clockStr, static_cast<int>(76 * s), FontKind::Light);
    ren_.drawText(ampm, clkX + clkW + static_cast<int>(14 * s), clkY + static_cast<int>(44 * s),
                  static_cast<int>(22 * s), {243, 245, 255, 230}, FontKind::Regular, 0, 0);
    int ampmW = ren_.measureTextWidth(ampm, static_cast<int>(22 * s), FontKind::Regular);
    int divX = clkX + clkW + ampmW + static_cast<int>(28 * s);
    ren_.fillRect(divX, clkY + static_cast<int>(34 * s), 2, static_cast<int>(36 * s), {255, 255, 255, 130});
    ren_.drawText(dateStr, divX + static_cast<int>(16 * s), clkY + static_cast<int>(44 * s),
                  static_cast<int>(18 * s), {243, 245, 255, 210}, FontKind::Regular, 0, 0);

    // Top-right action icons: 0 = Storage, 1 = Network, 2 = Settings
    int btnSize = static_cast<int>(54 * s);
    int gap = static_cast<int>(22 * s);
    int rightMargin = static_cast<int>(76 * s);
    int topY = static_cast<int>(76 * s);
    const char* capLabels[3] = {"Storage", "Wi-Fi & Network", "Settings"};
    Color ac = accentColor();

    for (int i = 0; i < 3; ++i) {
        int bx = w - rightMargin - (3 - i) * btnSize - (2 - i) * gap;
        bool focused = (homeZone_ == HomeZone::TopBar && topBtnIndex_ == i);
        Color fill = focused ? Color{255, 255, 255, 238} : Color{20, 24, 30, 135};
        Color border = focused ? Color{255, 255, 255, 255} : Color{255, 255, 255, 90};
        Color iconCol = focused ? Color{17, 17, 22, 255} : Color{243, 245, 255, 245};

        if (focused) {
            ren_.fillCircle(bx + btnSize / 2, topY + btnSize / 2, btnSize / 2 + 5, {ac.r, ac.g, ac.b, 95});
        }
        ren_.fillCircle(bx + btnSize / 2, topY + btnSize / 2, btnSize / 2, fill);
        ren_.strokeCircle(bx + btnSize / 2, topY + btnSize / 2, btnSize / 2, 2, border);

        int icx = bx + btnSize / 2;
        int icy = topY + btnSize / 2;
        int isz = static_cast<int>(26 * s);
        if (i == 0) ren_.drawIconStorage(icx, icy, isz, iconCol);
        else if (i == 1) ren_.drawIconWifi(icx, icy, isz, iconCol, metrics_.wifiConnected ? 4 : 2);
        else ren_.drawIconSettings(icx, icy, isz, iconCol);

        if (focused) {
            ren_.drawText(capLabels[i], w - rightMargin, topY + btnSize + static_cast<int>(14 * s),
                          static_cast<int>(17 * s), {243, 245, 255, 240}, FontKind::Regular, 2, 0);
        }
    }

    // Focused App Name above the dock
    if (!apps_.empty() && dockIndex_ >= 0 && dockIndex_ < static_cast<int>(apps_.size())) {
        const AppEntry& sel = apps_[dockIndex_];
        ren_.drawText(sel.name, static_cast<int>(92 * s), h - static_cast<int>(265 * s),
                      static_cast<int>(54 * s), {255, 255, 255, 255}, FontKind::Light, 0, 0);
        std::string subInfo = sel.category;
        if (sel.kind == AppKind::YouTubeTV) subInfo += "  |  Fullscreen TV Mode (Bezel-Free)";
        else if (sel.fromTerminal) subInfo += "  |  Added via Terminal";
        else if (sel.fromDesktopFile) subInfo += "  |  Installed OS App";
        ren_.drawText(subInfo, static_cast<int>(94 * s), h - static_cast<int>(204 * s),
                      static_cast<int>(16 * s), {200, 210, 235, 210}, FontKind::Regular, 0, 0);
    }

    // App count pill-free tabular label on right above dock
    std::string countLabel = std::to_string(dockIndex_ + 1) + " / " + std::to_string(apps_.size()) + " APPS";
    ren_.drawText(countLabel, w - rightMargin, h - static_cast<int>(204 * s),
                  static_cast<int>(15 * s), {190, 200, 225, 195}, FontKind::Mono, 2, 0);

    // Bottom Glass Dock
    int dockX = static_cast<int>(76 * s);
    int dockW = w - static_cast<int>(154 * s);
    int dockH = static_cast<int>(164 * s);
    int dockY = h - static_cast<int>(192 * s);
    int dockRad = static_cast<int>(44 * s);

    Color glassFill = state_.highContrast ? Color{10, 12, 24, 215} : Color{18, 22, 34, 115};
    ren_.fillGlassCard(dockX, dockY, dockW, dockH, dockRad, glassFill, {255, 255, 255, 70}, false, ac);

    ren_.pushClip(dockX + static_cast<int>(10 * s), dockY - static_cast<int>(16 * s),
                  dockW - static_cast<int>(20 * s), dockH + static_cast<int>(32 * s));

    int cardW = static_cast<int>(186 * s);
    int cardH = static_cast<int>(104 * s);
    int cardGap = static_cast<int>(34 * s);
    int startX = dockX + static_cast<int>(24 * s) - static_cast<int>(dockScrollX_);
    int cardY = dockY + (dockH - cardH) / 2;

    for (int i = 0; i < static_cast<int>(apps_.size()); ++i) {
        int cx = startX + i * (cardW + cardGap);
        if (cx + cardW < dockX - 40 || cx > dockX + dockW + 40) continue;

        const AppEntry& app = apps_[i];
        bool focused = (homeZone_ == HomeZone::Dock && dockIndex_ == i);

        int drawW = focused ? static_cast<int>(cardW * 1.09f) : cardW;
        int drawH = focused ? static_cast<int>(cardH * 1.09f) : cardH;
        int drawX = cx - (drawW - cardW) / 2;
        int drawY = cardY - (drawH - cardH) / 2;

        if (focused) {
            ren_.fillRoundedRect(drawX - 6, drawY - 6, drawW + 12, drawH + 12, static_cast<int>(20 * s), {255, 255, 255, 90});
        }
        ren_.fillGradientRoundedRect(drawX, drawY, drawW, drawH, static_cast<int>(16 * s), app.bgTop, app.bgBottom);
        if (focused) {
            ren_.strokeRoundedRect(drawX, drawY, drawW, drawH, static_cast<int>(16 * s), 3, {255, 255, 255, 235});
        } else {
            ren_.strokeRoundedRect(drawX, drawY, drawW, drawH, static_cast<int>(16 * s), 1, {255, 255, 255, 55});
        }

        int midX = drawX + drawW / 2;
        int midY = drawY + drawH / 2;

        if (app.kind == AppKind::YouTubeTV) {
            ren_.drawIconYouTube(drawX + static_cast<int>(44 * s), midY, static_cast<int>(34 * s));
            ren_.drawText("YouTube", drawX + static_cast<int>(70 * s), midY, static_cast<int>(24 * s),
                          {15, 15, 15, 255}, FontKind::Bold, 0, 1);
        } else if (app.kind == AppKind::Store) {
            ren_.drawIconStore(drawX + static_cast<int>(42 * s), midY, static_cast<int>(28 * s), {255, 255, 255, 245});
            ren_.drawText("Store", drawX + static_cast<int>(68 * s), midY, static_cast<int>(24 * s),
                          {255, 255, 255, 255}, FontKind::Bold, 0, 1);
        } else if (app.kind == AppKind::Terminal) {
            ren_.drawIconTerminal(drawX + static_cast<int>(42 * s), midY, static_cast<int>(28 * s), {92, 245, 185, 255});
            ren_.drawText("Terminal", drawX + static_cast<int>(68 * s), midY, static_cast<int>(22 * s),
                          {245, 248, 255, 255}, FontKind::Mono, 0, 1);
        } else if (app.kind == AppKind::Browser) {
            ren_.drawIconBrowser(drawX + static_cast<int>(42 * s), midY, static_cast<int>(28 * s), {255, 255, 255, 255});
            ren_.drawText("Browser", drawX + static_cast<int>(68 * s), midY, static_cast<int>(22 * s),
                          {255, 255, 255, 255}, FontKind::Bold, 0, 1);
        } else if (app.kind == AppKind::Files) {
            ren_.drawIconFiles(drawX + static_cast<int>(42 * s), midY, static_cast<int>(28 * s), {255, 255, 255, 255});
            ren_.drawText("Files", drawX + static_cast<int>(68 * s), midY, static_cast<int>(23 * s),
                          {255, 255, 255, 255}, FontKind::Bold, 0, 1);
        } else if (app.kind == AppKind::Music) {
            ren_.drawIconMusic(drawX + static_cast<int>(42 * s), midY, static_cast<int>(28 * s), {255, 255, 255, 255});
            ren_.drawText("Music", drawX + static_cast<int>(68 * s), midY, static_cast<int>(23 * s),
                          {255, 255, 255, 255}, FontKind::Bold, 0, 1);
        } else {
            // OS-discovered or Terminal-added app card
            std::string badge = app.badge.empty() ? "APP" : app.badge;
            ren_.drawText(badge, midX, midY - static_cast<int>(14 * s), static_cast<int>(12 * s),
                          {220, 232, 255, 200}, FontKind::Mono, 1, 1);
            ren_.drawText(app.name, midX, midY + static_cast<int>(12 * s), static_cast<int>(19 * s),
                          app.textColor, FontKind::Bold, 1, 1, drawW - static_cast<int>(24 * s));
        }
    }
    ren_.popClip();
}

void TVOSApp::renderSettings() {
    float s = ren_.scale();
    int w = ren_.width();
    int h = ren_.height();
    Color ac = accentColor();
    Color panelBg = state_.highContrast ? Color{10, 12, 24, 230} : Color{16, 20, 34, 185};
    Color border{255, 255, 255, 45};

    int padX = static_cast<int>(38 * s);
    int padY = static_cast<int>(30 * s);
    int sideW = static_cast<int>(310 * s);
    int gap = static_cast<int>(24 * s);
    int bottomPad = static_cast<int>(54 * s);
    int panelH = h - padY - bottomPad;

    // Sidebar glass panel
    ren_.fillGlassCard(padX, padY, sideW, panelH, static_cast<int>(24 * s), panelBg, border, false, ac);

    // Logo
    ren_.fillCircle(padX + static_cast<int>(34 * s), padY + static_cast<int>(34 * s), static_cast<int>(14 * s), ac);
    ren_.drawText("TV OS Settings", padX + static_cast<int>(60 * s), padY + static_cast<int>(34 * s),
                  static_cast<int>(21 * s), {243, 245, 255, 255}, FontKind::Bold, 0, 1);

    int navY = padY + static_cast<int>(76 * s);
    int navH = static_cast<int>(50 * s);
    int navGap = static_cast<int>(6 * s);

    for (int i = 0; i < static_cast<int>(settingsCategories_.size()); ++i) {
        int y = navY + i * (navH + navGap);
        if (y + navH > padY + panelH - 12) break;
        bool active = (i == settingsCatIndex_);
        bool focused = (settingsZone_ == SettingsFocusZone::Sidebar && active);
        Color rowFill = active ? Color{255, 255, 255, 34} : Color{255, 255, 255, 0};
        if (active || focused) {
            ren_.fillGlassCard(padX + static_cast<int>(14 * s), y, sideW - static_cast<int>(28 * s), navH,
                               static_cast<int>(14 * s), rowFill, {255, 255, 255, 40}, focused, ac, 4);
        }
        if (active) {
            ren_.fillRect(padX + static_cast<int>(16 * s), y + static_cast<int>(10 * s), 4, navH - static_cast<int>(20 * s), ac);
        }
        ren_.drawText(settingsCategories_[i], padX + static_cast<int>(34 * s), y + navH / 2,
                      static_cast<int>(19 * s), active ? Color{255, 255, 255, 255} : Color{165, 176, 210, 235},
                      active ? FontKind::Bold : FontKind::Regular, 0, 1);
    }

    // Main Panel
    int mainX = padX + sideW + gap;
    int mainW = w - mainX - padX;
    ren_.fillGlassCard(mainX, padY, mainW, panelH, static_cast<int>(24 * s), panelBg, border, false, ac);

    // Header
    std::string ampm, dateStr;
    std::string clk = formatClock(state_.clockFormat, ampm, dateStr);
    ren_.drawText(settingsCategories_[settingsCatIndex_], mainX + static_cast<int>(34 * s), padY + static_cast<int>(42 * s),
                  static_cast<int>(34 * s), {243, 245, 255, 255}, FontKind::Bold, 0, 1);
    ren_.drawText(clk + " " + ampm, mainX + mainW - static_cast<int>(34 * s), padY + static_cast<int>(42 * s),
                  static_cast<int>(20 * s), {165, 176, 210, 230}, FontKind::Mono, 2, 1);

    // Rows viewport
    int listX = mainX + static_cast<int>(28 * s);
    int listY = padY + static_cast<int>(84 * s);
    int listW = mainW - static_cast<int>(56 * s);
    int listH = panelH - static_cast<int>(104 * s);
    int rowH = static_cast<int>(82 * s);
    int rowGap = static_cast<int>(12 * s);

    if (settingsZone_ == SettingsFocusZone::Rows) {
        int focusTop = settingsRowIndex_ * (rowH + rowGap);
        int focusBottom = focusTop + rowH;
        if (focusTop < static_cast<int>(settingsScrollY_)) settingsScrollY_ = static_cast<float>(focusTop);
        if (focusBottom > static_cast<int>(settingsScrollY_) + listH) {
            settingsScrollY_ = static_cast<float>(focusBottom - listH);
        }
    }

    ren_.pushClip(listX - 6, listY - 6, listW + 12, listH + 12);
    for (int i = 0; i < static_cast<int>(settingsRows_.size()); ++i) {
        int ry = listY + i * (rowH + rowGap) - static_cast<int>(settingsScrollY_);
        if (ry + rowH < listY || ry > listY + listH) continue;

        const SettingRow& row = settingsRows_[i];
        bool focused = (settingsZone_ == SettingsFocusZone::Rows && settingsRowIndex_ == i);
        Color rFill = focused ? Color{255, 255, 255, 42} : Color{255, 255, 255, 18};
        Color rBorder = row.danger ? Color{255, 110, 130, 120} : Color{255, 255, 255, 32};

        ren_.fillGlassCard(listX, ry, listW, rowH, static_cast<int>(16 * s), rFill, rBorder, focused,
                           row.danger ? Color{255, 110, 130, 255} : ac, 5);

        Color labelCol = row.danger ? Color{255, 122, 138, 255} : Color{243, 245, 255, 255};
        ren_.drawText(row.label, listX + static_cast<int>(24 * s), ry + static_cast<int>(28 * s),
                      static_cast<int>(20 * s), labelCol, FontKind::Bold, 0, 1, listW - static_cast<int>(300 * s));
        ren_.drawText(row.description, listX + static_cast<int>(24 * s), ry + static_cast<int>(56 * s),
                      static_cast<int>(14 * s), {154, 164, 200, 235}, FontKind::Regular, 0, 1, listW - static_cast<int>(300 * s));

        int rightX = listX + listW - static_cast<int>(24 * s);
        int midY = ry + rowH / 2;

        if (row.type == SettingRowType::Toggle && row.boolPtr) {
            bool on = *row.boolPtr;
            int swW = static_cast<int>(58 * s);
            int swH = static_cast<int>(32 * s);
            ren_.fillRoundedRect(rightX - swW, midY - swH / 2, swW, swH, swH / 2,
                                 on ? ac : Color{255, 255, 255, 50});
            int knobX = on ? (rightX - swH / 2) : (rightX - swW + swH / 2);
            ren_.fillCircle(knobX, midY, static_cast<int>(12 * s), {255, 255, 255, 255});
        } else if (row.type == SettingRowType::Slider && row.intPtr) {
            int val = *row.intPtr;
            int slW = static_cast<int>(210 * s);
            int slH = static_cast<int>(10 * s);
            int slX = rightX - slW - static_cast<int>(54 * s);
            ren_.fillRoundedRect(slX, midY - slH / 2, slW, slH, slH / 2, {255, 255, 255, 45});
            int fillW = std::max(slH, slW * val / 100);
            ren_.fillRoundedRect(slX, midY - slH / 2, fillW, slH, slH / 2, ac);
            ren_.fillCircle(slX + fillW, midY, static_cast<int>(9 * s), {255, 255, 255, 255});
            ren_.drawText(std::to_string(val), rightX, midY, static_cast<int>(18 * s),
                          {200, 210, 235, 240}, FontKind::Mono, 2, 1);
        } else if (row.type == SettingRowType::Option && row.strPtr) {
            std::string optText = "<  " + *row.strPtr + "  >";
            int boxW = std::max(static_cast<int>(180 * s), ren_.measureTextWidth(optText, static_cast<int>(17 * s)) + static_cast<int>(28 * s));
            ren_.fillRoundedRect(rightX - boxW, midY - static_cast<int>(18 * s), boxW, static_cast<int>(36 * s),
                                 static_cast<int>(12 * s), {255, 255, 255, 30});
            ren_.drawText(optText, rightX - boxW / 2, midY, static_cast<int>(17 * s),
                          {243, 245, 255, 255}, FontKind::Regular, 1, 1);
        } else if (row.type == SettingRowType::StorageBar) {
            int barW = static_cast<int>(240 * s);
            int barH = static_cast<int>(14 * s);
            float pct = metrics_.diskTotalBytes > 0
                ? static_cast<float>(metrics_.diskUsedBytes) / static_cast<float>(metrics_.diskTotalBytes)
                : 0.4f;
            ren_.fillRoundedRect(rightX - barW, midY - barH / 2, barW, barH, barH / 2, {255, 255, 255, 36});
            ren_.fillRoundedRect(rightX - barW, midY - barH / 2, std::max(barH, static_cast<int>(barW * pct)),
                                 barH, barH / 2, {53, 224, 192, 255});
        } else {
            Color vCol = row.connected ? Color{53, 224, 192, 255}
                       : (row.danger ? Color{255, 122, 138, 255} : Color{180, 192, 224, 240});
            ren_.drawText(row.valueText, rightX, midY, static_cast<int>(17 * s), vCol,
                          row.connected || row.danger ? FontKind::Bold : FontKind::Regular, 2, 1);
        }
    }
    ren_.popClip();

    ren_.drawText("Arrows: Navigate   |   Enter: Select / Toggle   |   Esc: Back to Home",
                  w / 2, h - static_cast<int>(26 * s), static_cast<int>(15 * s),
                  {165, 176, 210, 220}, FontKind::Regular, 1, 1);
}

void TVOSApp::renderStore() {
    float s = ren_.scale();
    int w = ren_.width();
    int h = ren_.height();
    Color ac = accentColor();
    int pad = static_cast<int>(48 * s);

    ren_.fillRect(0, 0, w, h, {6, 9, 20, 195});
#ifdef _WIN32
    ren_.drawText("Windows App Store (Winget)", pad, pad, static_cast<int>(34 * s), {255, 255, 255, 255}, FontKind::Bold, 0, 0);
#else
    ren_.drawText("Linux App Store (Debian 13 APT)", pad, pad, static_cast<int>(34 * s), {255, 255, 255, 255}, FontKind::Bold, 0, 0);
#endif
    ren_.drawText("Installed packages automatically appear in your Home Apps Bar", pad, pad + static_cast<int>(44 * s),
                  static_cast<int>(16 * s), {154, 164, 200, 235}, FontKind::Regular, 0, 0);

    // Search box
    int sbX = w - pad - static_cast<int>(460 * s);
    int sbY = pad;
    int sbW = static_cast<int>(460 * s);
    int sbH = static_cast<int>(52 * s);
    ren_.fillGlassCard(sbX, sbY, sbW, sbH, static_cast<int>(16 * s), {255, 255, 255, 24},
                       {255, 255, 255, 55}, storeSearchFocused_, ac);
    std::string sbText = storeSearchQuery_.empty()
        ? (storeSearchFocused_ ? "Type package name..." : "Press / or Up to search packages...")
        : storeSearchQuery_ + (storeSearchFocused_ ? "_" : "");
    ren_.drawText(sbText, sbX + static_cast<int>(18 * s), sbY + sbH / 2, static_cast<int>(17 * s),
                  storeSearchQuery_.empty() ? Color{154, 164, 200, 210} : Color{255, 255, 255, 255},
                  FontKind::Regular, 0, 1);

    // 3-column grid
    int gridY = pad + static_cast<int>(92 * s);
    int gridW = w - pad * 2;
    int cols = 3;
    int gap = static_cast<int>(20 * s);
    int cardW = (gridW - gap * (cols - 1)) / cols;
    int cardH = static_cast<int>(158 * s);

    int currentRow = storeIndex_ / cols;
    if (currentRow < storeScrollRow_) storeScrollRow_ = currentRow;
    if (currentRow >= storeScrollRow_ + 4) storeScrollRow_ = currentRow - 3;

    int visibleTop = storeScrollRow_ * cols;
    for (int i = visibleTop; i < static_cast<int>(storeCatalog_.size()); ++i) {
        int localIdx = i - visibleTop;
        int r = localIdx / cols;
        int c = localIdx % cols;
        if (r >= 4) break;

        int cx = pad + c * (cardW + gap);
        int cy = gridY + r * (cardH + gap);
        const StorePackage& pkg = storeCatalog_[i];
        bool focused = (!storeSearchFocused_ && i == storeIndex_);

        ren_.fillGlassCard(cx, cy, cardW, cardH, static_cast<int>(20 * s),
                           focused ? Color{255, 255, 255, 38} : Color{255, 255, 255, 16},
                           {255, 255, 255, 36}, focused, ac);

        ren_.drawText(pkg.badge.empty() ? "PKG" : pkg.badge, cx + static_cast<int>(22 * s), cy + static_cast<int>(28 * s),
                      static_cast<int>(12 * s), ac, FontKind::Mono, 0, 1);
        ren_.drawText(pkg.installed ? "INSTALLED" : "INSTALL", cx + cardW - static_cast<int>(22 * s), cy + static_cast<int>(28 * s),
                      static_cast<int>(13 * s), pkg.installed ? Color{53, 224, 192, 255} : Color{243, 245, 255, 220},
                      FontKind::Bold, 2, 1);

        ren_.drawText(pkg.name, cx + static_cast<int>(22 * s), cy + static_cast<int>(64 * s),
                      static_cast<int>(23 * s), {255, 255, 255, 255}, FontKind::Bold, 0, 1, cardW - static_cast<int>(44 * s));
        ren_.drawText(pkg.summary, cx + static_cast<int>(22 * s), cy + static_cast<int>(98 * s),
                      static_cast<int>(15 * s), {165, 176, 210, 235}, FontKind::Regular, 0, 1, cardW - static_cast<int>(44 * s));
        ren_.drawText("pkg: " + pkg.id + "  |  " + pkg.category, cx + static_cast<int>(22 * s), cy + static_cast<int>(130 * s),
                      static_cast<int>(13 * s), {130, 142, 178, 220}, FontKind::Mono, 0, 1, cardW - static_cast<int>(44 * s));
    }

    if (!storeStatusMsg_.empty()) {
        ren_.drawText(storeStatusMsg_, pad, h - static_cast<int>(62 * s), static_cast<int>(16 * s),
                      {53, 224, 192, 255}, FontKind::Regular, 0, 1, w - pad * 2);
    }
    ren_.drawText("Arrows: Browse Store   |   Enter: Install / Launch   |   /: Search   |   Esc: Home",
                  w / 2, h - static_cast<int>(28 * s), static_cast<int>(15 * s),
                  {165, 176, 210, 225}, FontKind::Regular, 1, 1);
}

void TVOSApp::renderTerminal() {
    float s = ren_.scale();
    int w = ren_.width();
    int h = ren_.height();
    Color ac = accentColor();
    int pad = static_cast<int>(40 * s);

    ren_.fillRect(0, 0, w, h, {5, 8, 16, 225});
    ren_.fillGlassCard(pad, pad, w - pad * 2, h - pad * 2 - static_cast<int>(24 * s),
                       static_cast<int>(22 * s), {9, 13, 22, 235}, {255, 255, 255, 48}, false, ac);

    // Header
    ren_.drawText("TVosSapp Terminal  (addapp \"Name\" \"cmd\" | install <pkg> | exit)",
                  pad + static_cast<int>(26 * s), pad + static_cast<int>(30 * s),
                  static_cast<int>(19 * s), {92, 245, 185, 255}, FontKind::Mono, 0, 1);
    ren_.drawText("cwd: " + termCwd_, w - pad - static_cast<int>(26 * s), pad + static_cast<int>(30 * s),
                  static_cast<int>(14 * s), {154, 164, 200, 225}, FontKind::Mono, 2, 1);
    ren_.drawLine(pad + 12, pad + static_cast<int>(56 * s), w - pad - 12, pad + static_cast<int>(56 * s), {255, 255, 255, 32});

    // Output lines
    int textX = pad + static_cast<int>(26 * s);
    int topY = pad + static_cast<int>(72 * s);
    int bottomY = h - pad - static_cast<int>(84 * s);
    int fontPx = static_cast<int>(17 * s);
    int lineH = static_cast<int>(24 * s);
    int maxVisible = std::max(1, (bottomY - topY) / lineH);

    int total = static_cast<int>(termLines_.size());
    int endIdx = std::max(0, total - termScrollOffset_);
    int startIdx = std::max(0, endIdx - maxVisible);

    for (int i = startIdx; i < endIdx; ++i) {
        int y = topY + (i - startIdx) * lineH;
        Color col = (termLines_[i].find("$ ") != std::string::npos) ? Color{124, 196, 255, 255} : Color{226, 234, 248, 240};
        ren_.drawText(termLines_[i], textX, y, fontPx, col, FontKind::Mono, 0, 0, w - pad * 2 - static_cast<int>(52 * s));
    }

    // Prompt input line
    int promptY = h - pad - static_cast<int>(52 * s);
    ren_.fillRoundedRect(textX - 8, promptY - 8, w - pad * 2 - static_cast<int>(36 * s), static_cast<int>(40 * s),
                         static_cast<int>(10 * s), {255, 255, 255, 22});
    ren_.drawText("> " + termInput_ + "_", textX + 4, promptY + static_cast<int>(12 * s),
                  static_cast<int>(18 * s), {255, 255, 255, 255}, FontKind::Mono, 0, 1);

    ren_.drawText("Type shell or addapp commands + Enter   |   Up/Down: History   |   Esc: Home",
                  w / 2, h - static_cast<int>(24 * s), static_cast<int>(14 * s),
                  {154, 164, 200, 220}, FontKind::Regular, 1, 1);
}

void TVOSApp::renderFiles() {
    float s = ren_.scale();
    int w = ren_.width();
    int h = ren_.height();
    Color ac = accentColor();
    int pad = static_cast<int>(46 * s);

    ren_.fillRect(0, 0, w, h, {6, 10, 20, 205});
    ren_.drawText("Files Manager", pad, pad, static_cast<int>(34 * s), {255, 255, 255, 255}, FontKind::Bold, 0, 0);
    ren_.drawText(filesCwd_, pad, pad + static_cast<int>(44 * s), static_cast<int>(16 * s),
                  {154, 164, 200, 235}, FontKind::Mono, 0, 0);

    int listY = pad + static_cast<int>(84 * s);
    int listH = h - listY - static_cast<int>(70 * s);
    int rowH = static_cast<int>(56 * s);
    int rowGap = static_cast<int>(8 * s);
    int maxVisible = std::max(1, listH / (rowH + rowGap));

    if (filesIndex_ < filesScroll_) filesScroll_ = filesIndex_;
    if (filesIndex_ >= filesScroll_ + maxVisible) filesScroll_ = filesIndex_ - maxVisible + 1;

    for (int i = filesScroll_; i < static_cast<int>(fileItems_.size()) && i < filesScroll_ + maxVisible; ++i) {
        int ry = listY + (i - filesScroll_) * (rowH + rowGap);
        const auto& item = fileItems_[i];
        bool focused = (i == filesIndex_);
        ren_.fillGlassCard(pad, ry, w - pad * 2, rowH, static_cast<int>(14 * s),
                           focused ? Color{255, 255, 255, 40} : Color{255, 255, 255, 16},
                           {255, 255, 255, 32}, focused, ac);

        std::string kindTag = item.isDir ? "[DIR]" : (isImagePath(item.fullPath) ? "[IMG -> SET WALLPAPER]" : "[FILE]");
        Color tagCol = item.isDir ? Color{248, 178, 52, 255}
                     : (isImagePath(item.fullPath) ? Color{53, 224, 192, 255} : Color{154, 164, 200, 230});
        ren_.drawText(kindTag, pad + static_cast<int>(20 * s), ry + rowH / 2, static_cast<int>(14 * s), tagCol, FontKind::Mono, 0, 1);
        ren_.drawText(item.name, pad + static_cast<int>(240 * s), ry + rowH / 2, static_cast<int>(19 * s),
                      {243, 245, 255, 255}, FontKind::Regular, 0, 1, w - pad * 2 - static_cast<int>(380 * s));
        if (!item.isDir) {
            ren_.drawText(formatBytes(item.sizeBytes), w - pad - static_cast<int>(22 * s), ry + rowH / 2,
                          static_cast<int>(15 * s), {154, 164, 200, 225}, FontKind::Mono, 2, 1);
        }
    }

    ren_.drawText("Up/Down: Navigate   |   Enter: Open / Set Image as Wallpaper   |   Left: Parent   |   Esc: Home",
                  w / 2, h - static_cast<int>(26 * s), static_cast<int>(15 * s),
                  {165, 176, 210, 225}, FontKind::Regular, 1, 1);
}

void TVOSApp::renderModal() {
    float s = ren_.scale();
    int w = ren_.width();
    int h = ren_.height();
    Color ac = accentColor();

    ren_.fillRect(0, 0, w, h, {3, 5, 12, 175});
    int mw = static_cast<int>(490 * s);
    int mh = static_cast<int>(240 * s);
    int mx = (w - mw) / 2;
    int my = (h - mh) / 2;

    ren_.fillGlassCard(mx, my, mw, mh, static_cast<int>(24 * s), {22, 26, 42, 245}, {255, 255, 255, 70}, false, ac);
    ren_.drawText(modalTitle_, mx + mw / 2, my + static_cast<int>(54 * s), static_cast<int>(26 * s),
                  {255, 255, 255, 255}, FontKind::Bold, 1, 1);
    ren_.drawText(modalBody_, mx + mw / 2, my + static_cast<int>(106 * s), static_cast<int>(17 * s),
                  {180, 190, 222, 240}, FontKind::Regular, 1, 1, mw - static_cast<int>(48 * s));

    int btnW = static_cast<int>(168 * s);
    int btnH = static_cast<int>(48 * s);
    int btnY = my + mh - static_cast<int>(78 * s);
    int cancelX = mx + mw / 2 - btnW - static_cast<int>(14 * s);
    int okX = mx + mw / 2 + static_cast<int>(14 * s);

    ren_.fillGlassCard(cancelX, btnY, btnW, btnH, static_cast<int>(14 * s),
                       modalBtnIndex_ == 0 ? Color{255, 255, 255, 55} : Color{255, 255, 255, 22},
                       {255, 255, 255, 65}, modalBtnIndex_ == 0, ac);
    ren_.drawText("Cancel", cancelX + btnW / 2, btnY + btnH / 2, static_cast<int>(18 * s),
                  {255, 255, 255, 255}, FontKind::Bold, 1, 1);

    ren_.fillGlassCard(okX, btnY, btnW, btnH, static_cast<int>(14 * s),
                       modalBtnIndex_ == 1 ? Color{229, 55, 82, 220} : Color{229, 55, 82, 85},
                       {255, 120, 140, 160}, modalBtnIndex_ == 1, {255, 110, 130, 255});
    ren_.drawText(modalConfirmLabel_, okX + btnW / 2, btnY + btnH / 2, static_cast<int>(18 * s),
                  {255, 255, 255, 255}, FontKind::Bold, 1, 1);
}

void TVOSApp::renderToast() {
    float s = ren_.scale();
    int w = ren_.width();
    int h = ren_.height();
    int textW = ren_.measureTextWidth(toastMsg_, static_cast<int>(17 * s), FontKind::Regular);
    int boxW = std::min(w - 80, textW + static_cast<int>(56 * s));
    int boxH = static_cast<int>(46 * s);
    int bx = (w - boxW) / 2;
    int by = h - static_cast<int>(255 * s);
    ren_.fillGlassCard(bx, by, boxW, boxH, boxH / 2, {16, 20, 34, 235}, {255, 255, 255, 80}, false, accentColor());
    ren_.drawText(toastMsg_, w / 2, by + boxH / 2, static_cast<int>(17 * s), {243, 245, 255, 255}, FontKind::Regular, 1, 1);
}

} // namespace tvos
