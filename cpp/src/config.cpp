#include "config.hpp"
#include "platform.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace tvos::config {

namespace {

std::string trim(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) ++start;
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) --end;
    return s.substr(start, end - start);
}

std::string escapeField(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        if (c == '\\') out += "\\\\";
        else if (c == '\n') out += "\\n";
        else if (c == '|') out += "\\p";
        else out += c;
    }
    return out;
}

std::string unescapeField(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            char n = s[i + 1];
            if (n == '\\') { out += '\\'; ++i; continue; }
            if (n == 'n') { out += '\n'; ++i; continue; }
            if (n == 'p') { out += '|'; ++i; continue; }
        }
        out += s[i];
    }
    return out;
}

std::vector<std::string> splitPipe(const std::string& line) {
    std::vector<std::string> parts;
    std::string cur;
    for (size_t i = 0; i < line.size(); ++i) {
        if (line[i] == '\\' && i + 1 < line.size()) {
            cur += line[i];
            cur += line[i + 1];
            ++i;
        } else if (line[i] == '|') {
            parts.push_back(unescapeField(cur));
            cur.clear();
        } else {
            cur += line[i];
        }
    }
    parts.push_back(unescapeField(cur));
    return parts;
}

std::string slugify(const std::string& name) {
    std::string out = "term_";
    for (char c : name) {
        if (std::isalnum(static_cast<unsigned char>(c))) {
            out += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        } else if (c == ' ' || c == '-' || c == '_') {
            out += '_';
        }
    }
    return out;
}

void ensureConfigDir() {
    std::error_code ec;
    fs::create_directories(platform::getConfigDir(), ec);
}

} // namespace

std::string settingsFilePath() {
    return (fs::path(platform::getConfigDir()) / "settings.conf").string();
}

std::string customAppsFilePath() {
    return (fs::path(platform::getConfigDir()) / "terminal_apps.db").string();
}

std::string hiddenAppsFilePath() {
    return (fs::path(platform::getConfigDir()) / "hidden_apps.txt").string();
}

void loadSettings(AppState& st) {
    std::ifstream in(settingsFilePath());
    if (!in.is_open()) return;
    std::string line;
    while (std::getline(in, line)) {
        auto pos = line.find('=');
        if (pos == std::string::npos) continue;
        std::string k = trim(line.substr(0, pos));
        std::string v = trim(line.substr(pos + 1));
        auto asBool = [&](bool& dst) { dst = (v == "1" || v == "true"); };
        auto asInt = [&](int& dst, int lo, int hi) {
            try { dst = std::clamp(std::stoi(v), lo, hi); } catch (...) {}
        };

        if (k == "wifi") asBool(st.wifi);
        else if (k == "bluetooth") asBool(st.bluetooth);
        else if (k == "hdr") asBool(st.hdr);
        else if (k == "gameMode") asBool(st.gameMode);
        else if (k == "motionSmooth") asBool(st.motionSmooth);
        else if (k == "nightLight") asBool(st.nightLight);
        else if (k == "dolbyAtmos") asBool(st.dolbyAtmos);
        else if (k == "nightSound") asBool(st.nightSound);
        else if (k == "navSounds") asBool(st.navSounds);
        else if (k == "autoUpdate") asBool(st.autoUpdate);
        else if (k == "openLastApp") asBool(st.openLastApp);
        else if (k == "unknownSources") asBool(st.unknownSources);
        else if (k == "highContrast") asBool(st.highContrast);
        else if (k == "reduceMotion") asBool(st.reduceMotion);
        else if (k == "screenReader") asBool(st.screenReader);
        else if (k == "captions") asBool(st.captions);
        else if (k == "personalizedAds") asBool(st.personalizedAds);
        else if (k == "usageData") asBool(st.usageData);
        else if (k == "mic") asBool(st.mic);
        else if (k == "camera") asBool(st.camera);
        else if (k == "pinLock") asBool(st.pinLock);
        else if (k == "hdmiCec") asBool(st.hdmiCec);
        else if (k == "wakeOnNet") asBool(st.wakeOnNet);
        else if (k == "showAllSystemApps") asBool(st.showAllSystemApps);
        else if (k == "brightness") asInt(st.brightness, 20, 100);
        else if (k == "contrast") asInt(st.contrast, 0, 100);
        else if (k == "colorLevel") asInt(st.colorLevel, 0, 100);
        else if (k == "sharpness") asInt(st.sharpness, 0, 100);
        else if (k == "volume") asInt(st.volume, 0, 100);
        else if (k == "balance") asInt(st.balance, 0, 100);
        else if (k == "warmth") asInt(st.warmth, 0, 100);
        else if (k == "overscan") asInt(st.overscan, 0, 20);
        else if (k == "dns") st.dns = v;
        else if (k == "resolution") st.resolution = v;
        else if (k == "refreshRate") st.refreshRate = v;
        else if (k == "aspectRatio") st.aspectRatio = v;
        else if (k == "screenSaver") st.screenSaver = v;
        else if (k == "pictureMode") st.pictureMode = v;
        else if (k == "soundOutput") st.soundOutput = v;
        else if (k == "soundMode") st.soundMode = v;
        else if (k == "downloadLimit") st.downloadLimit = v;
        else if (k == "textSize") st.textSize = v;
        else if (k == "accent") st.accent = v;
        else if (k == "parental") st.parental = v;
        else if (k == "language") st.language = v;
        else if (k == "timeZone") st.timeZone = v;
        else if (k == "clockFormat") st.clockFormat = v;
        else if (k == "onPowerUp") st.onPowerUp = v;
        else if (k == "sleepTimer") st.sleepTimer = v;
        else if (k == "wallpaperId") st.wallpaperId = v;
        else if (k == "customWallpaperPath") st.customWallpaperPath = v;
        else if (k == "connectedWifi") st.connectedWifi = v;
        else if (k == "connectedBt") st.connectedBt = v;
    }
}

void saveSettings(const AppState& st) {
    ensureConfigDir();
    std::ofstream out(settingsFilePath(), std::ios::trunc);
    if (!out.is_open()) return;
    auto wb = [&](const char* k, bool v) { out << k << "=" << (v ? 1 : 0) << "\n"; };
    auto wi = [&](const char* k, int v) { out << k << "=" << v << "\n"; };
    auto ws = [&](const char* k, const std::string& v) { out << k << "=" << v << "\n"; };

    wb("wifi", st.wifi);
    wb("bluetooth", st.bluetooth);
    wb("hdr", st.hdr);
    wb("gameMode", st.gameMode);
    wb("motionSmooth", st.motionSmooth);
    wb("nightLight", st.nightLight);
    wb("dolbyAtmos", st.dolbyAtmos);
    wb("nightSound", st.nightSound);
    wb("navSounds", st.navSounds);
    wb("autoUpdate", st.autoUpdate);
    wb("openLastApp", st.openLastApp);
    wb("unknownSources", st.unknownSources);
    wb("highContrast", st.highContrast);
    wb("reduceMotion", st.reduceMotion);
    wb("screenReader", st.screenReader);
    wb("captions", st.captions);
    wb("personalizedAds", st.personalizedAds);
    wb("usageData", st.usageData);
    wb("mic", st.mic);
    wb("camera", st.camera);
    wb("pinLock", st.pinLock);
    wb("hdmiCec", st.hdmiCec);
    wb("wakeOnNet", st.wakeOnNet);
    wb("showAllSystemApps", st.showAllSystemApps);

    wi("brightness", st.brightness);
    wi("contrast", st.contrast);
    wi("colorLevel", st.colorLevel);
    wi("sharpness", st.sharpness);
    wi("volume", st.volume);
    wi("balance", st.balance);
    wi("warmth", st.warmth);
    wi("overscan", st.overscan);

    ws("dns", st.dns);
    ws("resolution", st.resolution);
    ws("refreshRate", st.refreshRate);
    ws("aspectRatio", st.aspectRatio);
    ws("screenSaver", st.screenSaver);
    ws("pictureMode", st.pictureMode);
    ws("soundOutput", st.soundOutput);
    ws("soundMode", st.soundMode);
    ws("downloadLimit", st.downloadLimit);
    ws("textSize", st.textSize);
    ws("accent", st.accent);
    ws("parental", st.parental);
    ws("language", st.language);
    ws("timeZone", st.timeZone);
    ws("clockFormat", st.clockFormat);
    ws("onPowerUp", st.onPowerUp);
    ws("sleepTimer", st.sleepTimer);
    ws("wallpaperId", st.wallpaperId);
    ws("customWallpaperPath", st.customWallpaperPath);
    ws("connectedWifi", st.connectedWifi);
    ws("connectedBt", st.connectedBt);
}

std::vector<AppEntry> loadCustomApps() {
    std::vector<AppEntry> apps;
    std::ifstream in(customAppsFilePath());
    if (!in.is_open()) return apps;
    std::string line;
    while (std::getline(in, line)) {
        if (trim(line).empty() || line[0] == '#') continue;
        auto parts = splitPipe(line);
        if (parts.size() < 3) continue;
        AppEntry a;
        a.id = parts[0];
        a.name = parts[1];
        a.command = parts[2];
        a.badge = parts.size() >= 4 && !parts[3].empty()
            ? parts[3]
            : (a.name.empty() ? "APP" : a.name.substr(0, std::min<size_t>(2, a.name.size())));
        a.category = "Terminal Added";
        a.kind = AppKind::CustomTerminal;
        a.fromTerminal = true;
        a.bgTop = Color{48, 118, 102, 255};
        a.bgBottom = Color{24, 62, 58, 255};
        apps.push_back(std::move(a));
    }
    return apps;
}

void saveCustomApps(const std::vector<AppEntry>& apps) {
    ensureConfigDir();
    std::ofstream out(customAppsFilePath(), std::ios::trunc);
    if (!out.is_open()) return;
    out << "# TVosSapp Terminal-Added Apps (id|name|command|badge)\n";
    for (const auto& a : apps) {
        out << escapeField(a.id) << "|"
            << escapeField(a.name) << "|"
            << escapeField(a.command) << "|"
            << escapeField(a.badge) << "\n";
    }
}

bool addCustomApp(const std::string& name, const std::string& command, const std::string& badge) {
    std::string cleanName = trim(name);
    std::string cleanCmd = trim(command);
    if (cleanName.empty() || cleanCmd.empty()) return false;

    auto apps = loadCustomApps();
    std::string id = slugify(cleanName);

    for (auto& existing : apps) {
        if (existing.id == id || existing.name == cleanName) {
            existing.command = cleanCmd;
            if (!badge.empty()) existing.badge = badge;
            saveCustomApps(apps);
            return true;
        }
    }

    AppEntry entry;
    entry.id = id;
    entry.name = cleanName;
    entry.command = cleanCmd;
    entry.badge = badge.empty()
        ? cleanName.substr(0, std::min<size_t>(2, cleanName.size()))
        : badge;
    entry.fromTerminal = true;
    entry.kind = AppKind::CustomTerminal;
    apps.push_back(std::move(entry));
    saveCustomApps(apps);
    return true;
}

bool removeCustomApp(const std::string& nameOrId) {
    std::string target = trim(nameOrId);
    if (target.empty()) return false;
    auto apps = loadCustomApps();
    auto lower = [](std::string s) {
        for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return s;
    };
    std::string lt = lower(target);
    size_t before = apps.size();
    apps.erase(std::remove_if(apps.begin(), apps.end(), [&](const AppEntry& a) {
        return lower(a.name) == lt || lower(a.id) == lt;
    }), apps.end());
    if (apps.size() == before) return false;
    saveCustomApps(apps);
    return true;
}

std::vector<std::string> loadHiddenAppIds() {
    std::vector<std::string> ids;
    std::ifstream in(hiddenAppsFilePath());
    std::string line;
    while (std::getline(in, line)) {
        std::string t = trim(line);
        if (!t.empty()) ids.push_back(t);
    }
    return ids;
}

void saveHiddenAppIds(const std::vector<std::string>& ids) {
    ensureConfigDir();
    std::ofstream out(hiddenAppsFilePath(), std::ios::trunc);
    for (const auto& id : ids) {
        out << id << "\n";
    }
}

uint64_t getCustomAppsMTime() {
    std::error_code ec;
    auto p = fs::path(customAppsFilePath());
    if (!fs::exists(p, ec)) return 0;
    auto ftime = fs::last_write_time(p, ec);
    if (ec) return 0;
    return static_cast<uint64_t>(ftime.time_since_epoch().count());
}

} // namespace tvos::config
