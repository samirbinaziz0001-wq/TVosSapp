#include "browser_engine.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace tvos::browser {

namespace {

std::string lowerAscii(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

std::string jsonEscape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (char c : s) {
        if (c == '\\') out += "\\\\";
        else if (c == '"') out += "\\\"";
        else if (c == '\n') out += "\\n";
        else out += c;
    }
    return out;
}

void writeFileAlways(const fs::path& p, const std::string& content) {
    std::error_code ec;
    fs::create_directories(p.parent_path(), ec);
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    if (out.is_open()) {
        out.write(content.data(), static_cast<std::streamsize>(content.size()));
    }
}

// Ensures Chromium Preferences keeps session/cookies/logins saved while clearing
// any crashed exit flag so "Restore pages?" popup never interrupts TV fullscreen.
void ensureChromiumPreferences(const fs::path& profileDir) {
    std::error_code ec;
    fs::path defDir = profileDir / "Default";
    fs::create_directories(defDir, ec);
    fs::path prefPath = defDir / "Preferences";

    if (!fs::exists(prefPath, ec)) {
        const std::string initialPrefs =
            "{\n"
            "  \"credentials_enable_service\": true,\n"
            "  \"profile\": {\n"
            "    \"exit_type\": \"Normal\",\n"
            "    \"exited_cleanly\": true\n"
            "  },\n"
            "  \"session\": {\n"
            "    \"restore_on_startup\": 1\n"
            "  },\n"
            "  \"browser\": {\n"
            "    \"check_default_browser\": false\n"
            "  }\n"
            "}\n";
        writeFileAlways(prefPath, initialPrefs);
        return;
    }

    std::ifstream in(prefPath, std::ios::binary);
    if (!in.is_open()) return;
    std::ostringstream ss;
    ss << in.rdbuf();
    std::string data = ss.str();
    in.close();

    bool changed = false;
    auto replaceAll = [&](const std::string& from, const std::string& to) {
        size_t pos = 0;
        while ((pos = data.find(from, pos)) != std::string::npos) {
            data.replace(pos, from.size(), to);
            pos += to.size();
            changed = true;
        }
    };
    replaceAll("\"exit_type\":\"Crashed\"", "\"exit_type\":\"Normal\"");
    replaceAll("\"exit_type\": \"Crashed\"", "\"exit_type\": \"Normal\"");
    replaceAll("\"exited_cleanly\":false", "\"exited_cleanly\":true");
    replaceAll("\"exited_cleanly\": false", "\"exited_cleanly\": true");

    if (changed) {
        std::ofstream out(prefPath, std::ios::binary | std::ios::trunc);
        if (out.is_open()) {
            out.write(data.data(), static_cast<std::streamsize>(data.size()));
        }
    }
}

void writeUaSwitcherExtension(const fs::path& extDir) {
    const std::string uaEsc = jsonEscape(YOUTUBE_TV_USER_AGENT);

    // Scoped to youtube.com/tv when loaded in general browser, and full youtube.com in yt_tv_profile:
    // Matching *://*.youtube.com/tv* + *://youtube.com/tv* in general, or matching all youtube.com
    // requests via rules.json. Here we match *://*.youtube.com/* so TV assets, sign-in & API calls
    // stay consistent inside the Browser Engine Lite TV session.
    const std::string manifest =
        "{\n"
        "  \"manifest_version\": 3,\n"
        "  \"name\": \"TVosSapp Browser Engine Lite UA Spoofer\",\n"
        "  \"version\": \"1.0.0\",\n"
        "  \"description\": \"Applies Smart TV Tizen 9.0 User-Agent for YouTube TV inside TVosSapp Browser Engine Lite.\",\n"
        "  \"permissions\": [\"declarativeNetRequest\"],\n"
        "  \"host_permissions\": [\"*://*.youtube.com/*\", \"*://youtube.com/*\"],\n"
        "  \"declarative_net_request\": {\n"
        "    \"rule_resources\": [{\n"
        "      \"id\": \"tvos_yt_ua\",\n"
        "      \"enabled\": true,\n"
        "      \"path\": \"rules.json\"\n"
        "    }]\n"
        "  },\n"
        "  \"content_scripts\": [{\n"
        "    \"matches\": [\"*://*.youtube.com/tv*\", \"*://youtube.com/tv*\"],\n"
        "    \"js\": [\"spoof.js\"],\n"
        "    \"run_at\": \"document_start\",\n"
        "    \"world\": \"MAIN\"\n"
        "  }]\n"
        "}\n";

    const std::string rules =
        "[\n"
        "  {\n"
        "    \"id\": 1,\n"
        "    \"priority\": 1,\n"
        "    \"action\": {\n"
        "      \"type\": \"modifyHeaders\",\n"
        "      \"requestHeaders\": [\n"
        "        { \"header\": \"User-Agent\", \"operation\": \"set\", \"value\": \"" + uaEsc + "\" }\n"
        "      ]\n"
        "    },\n"
        "    \"condition\": {\n"
        "      \"urlFilter\": \"||youtube.com/tv\",\n"
        "      \"resourceTypes\": [\"main_frame\", \"sub_frame\", \"xmlhttprequest\", \"script\", \"other\"]\n"
        "    }\n"
        "  }\n"
        "]\n";

    const std::string spoofJs =
        "(() => {\n"
        "  const tvUA = \"" + uaEsc + "\";\n"
        "  try {\n"
        "    Object.defineProperty(navigator, 'userAgent', { get: () => tvUA, configurable: true });\n"
        "    Object.defineProperty(navigator, 'appVersion', { get: () => tvUA.replace(/^Mozilla\\//, ''), configurable: true });\n"
        "    Object.defineProperty(navigator, 'platform', { get: () => 'Linux armv8l', configurable: true });\n"
        "    Object.defineProperty(navigator, 'vendor', { get: () => 'Samsung', configurable: true });\n"
        "    if ('userAgentData' in navigator) {\n"
        "      const fakeUAData = {\n"
        "        brands: [\n"
        "          { brand: 'Chromium', version: '120' },\n"
        "          { brand: 'SamsungBrowser', version: '8.0' }\n"
        "        ],\n"
        "        mobile: false,\n"
        "        platform: 'Tizen',\n"
        "        getHighEntropyValues: async () => ({\n"
        "          brands: [{ brand: 'Chromium', version: '120' }],\n"
        "          mobile: false,\n"
        "          platform: 'Tizen',\n"
        "          platformVersion: '9.0',\n"
        "          architecture: 'arm',\n"
        "          model: 'SMART-TV',\n"
        "          uaFullVersion: '120.0.6099.5'\n"
        "        })\n"
        "      };\n"
        "      Object.defineProperty(navigator, 'userAgentData', { get: () => fakeUAData, configurable: true });\n"
        "    }\n"
        "  } catch (_) {}\n"
        "})();\n";

    writeFileAlways(extDir / "manifest.json", manifest);
    writeFileAlways(extDir / "rules.json", rules);
    writeFileAlways(extDir / "spoof.js", spoofJs);
}

void ensureFirefoxPreferences(const fs::path& profileDir, bool spoofYouTubeUa) {
    std::error_code ec;
    fs::create_directories(profileDir, ec);
    std::string prefs =
        "user_pref(\"browser.startup.page\", 3);\n"
        "user_pref(\"signon.rememberSignons\", true);\n"
        "user_pref(\"privacy.sanitize.sanitizeOnShutdown\", false);\n"
        "user_pref(\"browser.sessionstore.resume_from_crash\", false);\n"
        "user_pref(\"full-screen-api.warning.timeout\", 0);\n";
    if (spoofYouTubeUa) {
        prefs += "user_pref(\"general.useragent.override\", \"" + jsonEscape(YOUTUBE_TV_USER_AGENT) + "\");\n";
    }
    writeFileAlways(profileDir / "user.js", prefs);
}

} // namespace

EnginePaths preparePersistentEngine(const std::string& configDir) {
    fs::path root = fs::path(configDir) / "browser_engine_lite";
    EnginePaths p;
    p.engineRoot = root.string();
    p.defaultProfileDir = (root / "default_profile").string();
    p.youtubeProfileDir = (root / "yt_tv_profile").string();
    p.uaExtensionDir = (root / "extensions" / "tvos_ua_switcher").string();
    p.firefoxProfileDir = (root / "ff_profile").string();
    p.firefoxYoutubeProfileDir = (root / "ff_yt_profile").string();

    ensureChromiumPreferences(root / "default_profile");
    ensureChromiumPreferences(root / "yt_tv_profile");
    writeUaSwitcherExtension(root / "extensions" / "tvos_ua_switcher");
    ensureFirefoxPreferences(root / "ff_profile", false);
    ensureFirefoxPreferences(root / "ff_yt_profile", true);
    return p;
}

bool isWebUrl(const std::string& cmd) {
    std::string lc = lowerAscii(cmd);
    return lc.rfind("http://", 0) == 0 || lc.rfind("https://", 0) == 0;
}

bool isYouTubeTvUrl(const std::string& url) {
    std::string lc = lowerAscii(url);
    return lc.find("youtube.com/tv") != std::string::npos;
}

} // namespace tvos::browser
