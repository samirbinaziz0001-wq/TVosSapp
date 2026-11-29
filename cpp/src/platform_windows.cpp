#include "platform.hpp"
#include "browser_engine.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <winsock2.h>
#include <iphlpapi.h>
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <objbase.h>
#include <tlhelp32.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <set>
#include <sstream>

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

std::wstring utf8ToWide(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

std::string wideToUtf8(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), s.data(), n, nullptr, nullptr);
    return s;
}

std::string envVar(const char* name) {
    const char* v = std::getenv(name);
    return v ? std::string(v) : "";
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

std::string runCapture(const std::string& cmd, int* exitCode = nullptr) {
    std::string result;
    std::array<char, 4096> buf{};
    FILE* pipe = _popen(cmd.c_str(), "r");
    if (!pipe) {
        if (exitCode) *exitCode = -1;
        return "";
    }
    while (fgets(buf.data(), static_cast<int>(buf.size()), pipe) != nullptr) {
        result += buf.data();
    }
    int rc = _pclose(pipe);
    if (exitCode) *exitCode = rc;
    return result;
}

bool resolveShortcut(const std::wstring& lnkPath, std::string& outTarget, std::string& outArgs) {
    IShellLinkW* psl = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, reinterpret_cast<void**>(&psl));
    if (FAILED(hr) || !psl) return false;

    IPersistFile* ppf = nullptr;
    hr = psl->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&ppf));
    bool ok = false;
    if (SUCCEEDED(hr) && ppf) {
        if (SUCCEEDED(ppf->Load(lnkPath.c_str(), STGM_READ))) {
            wchar_t target[MAX_PATH]{};
            wchar_t args[1024]{};
            WIN32_FIND_DATAW wfd{};
            if (SUCCEEDED(psl->GetPath(target, MAX_PATH, &wfd, SLGP_RAWPATH))) {
                psl->GetArguments(args, 1024);
                outTarget = wideToUtf8(target);
                outArgs = wideToUtf8(args);
                ok = !outTarget.empty();
            }
        }
        ppf->Release();
    }
    psl->Release();
    return ok;
}

std::string findWindowsBrowser() {
    const std::vector<std::string> candidates = {
        envVar("ProgramFiles(x86)") + "\\Microsoft\\Edge\\Application\\msedge.exe",
        envVar("ProgramFiles") + "\\Microsoft\\Edge\\Application\\msedge.exe",
        envVar("ProgramFiles") + "\\Google\\Chrome\\Application\\chrome.exe",
        envVar("ProgramFiles(x86)") + "\\Google\\Chrome\\Application\\chrome.exe",
        envVar("LocalAppData") + "\\Google\\Chrome\\Application\\chrome.exe",
        envVar("ProgramFiles") + "\\BraveSoftware\\Brave-Browser\\Application\\brave.exe"
    };
    std::error_code ec;
    for (const auto& p : candidates) {
        if (!p.empty() && fs::exists(p, ec)) return p;
    }
    return "";
}

} // namespace

std::string getHomeDir() {
    std::string u = envVar("USERPROFILE");
    if (!u.empty()) return u;
    return "C:\\";
}

std::string getConfigDir() {
    std::string appdata = envVar("APPDATA");
    if (appdata.empty()) appdata = getHomeDir();
    return (fs::path(appdata) / "TVosSapp").string();
}

std::vector<AppEntry> discoverInstalledApps() {
    std::vector<AppEntry> result;
    std::set<std::string> seenNames;

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    const std::vector<std::string> startDirs = {
        envVar("ProgramData") + "\\Microsoft\\Windows\\Start Menu\\Programs",
        envVar("APPDATA") + "\\Microsoft\\Windows\\Start Menu\\Programs"
    };

    for (const auto& dir : startDirs) {
        std::error_code ec;
        if (dir.empty() || !fs::exists(dir, ec)) continue;
        for (const auto& entry : fs::recursive_directory_iterator(dir, fs::directory_options::skip_permission_denied, ec)) {
            if (ec) break;
            if (!entry.is_regular_file(ec)) continue;
            if (lowerStr(entry.path().extension().string()) != ".lnk") continue;

            std::string name = entry.path().stem().string();
            std::string lname = lowerStr(name);
            if (lname.find("uninstall") != std::string::npos ||
                lname.find("readme") != std::string::npos ||
                lname.find("help") != std::string::npos ||
                lname.find("tvossapp") != std::string::npos) {
                continue;
            }
            if (seenNames.count(lname)) continue;

            std::string target, args;
            if (!resolveShortcut(entry.path().wstring(), target, args)) continue;
            std::string ltarget = lowerStr(target);
            if (ltarget.find("unins") != std::string::npos) continue;

            seenNames.insert(lname);
            AppEntry app;
            app.id = "win_" + lname;
            app.name = name;
            app.command = "\"" + target + "\"" + (args.empty() ? "" : (" " + args));
            app.category = "Windows App";
            app.badge = name.substr(0, std::min<size_t>(2, name.size()));
            app.kind = AppKind::NativeOS;
            app.fromDesktopFile = true;
            auto pal = paletteForName(name);
            app.bgTop = pal.first;
            app.bgBottom = pal.second;
            result.push_back(std::move(app));
        }
    }

    CoUninitialize();

    const std::vector<std::pair<std::string, std::string>> builtins = {
        {"Notepad", "notepad.exe"},
        {"Calculator", "calc.exe"},
        {"File Explorer", "explorer.exe"},
        {"Task Manager", "taskmgr.exe"},
        {"Paint", "mspaint.exe"}
    };
    for (const auto& b : builtins) {
        std::string ln = lowerStr(b.first);
        if (seenNames.count(ln)) continue;
        seenNames.insert(ln);
        AppEntry app;
        app.id = "win_" + ln;
        app.name = b.first;
        app.command = b.second;
        app.category = "Windows App";
        app.badge = b.first.substr(0, 2);
        app.kind = AppKind::NativeOS;
        auto pal = paletteForName(b.first);
        app.bgTop = pal.first;
        app.bgBottom = pal.second;
        result.push_back(std::move(app));
    }

    std::sort(result.begin(), result.end(), [](const AppEntry& a, const AppEntry& b) {
        return lowerStr(a.name) < lowerStr(b.name);
    });
    return result;
}

std::vector<WallpaperEntry> discoverLocalWallpapers() {
    std::vector<WallpaperEntry> list;
    const std::vector<std::string> dirs = {
        getHomeDir() + "\\Pictures",
        getHomeDir() + "\\Pictures\\Wallpapers",
        "C:\\Windows\\Web\\Wallpaper"
    };
    const std::set<std::string> exts = {".jpg", ".jpeg", ".png", ".bmp", ".webp"};

    for (const auto& dir : dirs) {
        std::error_code ec;
        if (!fs::exists(dir, ec)) continue;
        for (const auto& entry : fs::recursive_directory_iterator(dir, fs::directory_options::skip_permission_denied, ec)) {
            if (ec) break;
            if (!entry.is_regular_file(ec)) continue;
            if (!exts.count(lowerStr(entry.path().extension().string()))) continue;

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

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    std::wstring cmdLine = L"cmd.exe /c start \"\" " + utf8ToWide(command);
    if (CreateProcessW(nullptr, cmdLine.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        return true;
    }

    HINSTANCE res = ShellExecuteW(nullptr, L"open", utf8ToWide(command).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    if (reinterpret_cast<INT_PTR>(res) > 32) return true;

    outError = "Failed to launch: " + command;
    return false;
}

namespace {

DWORD g_ytProcessId = 0;

struct EnumCloseCtx {
    std::set<DWORD> pids;
    bool allowTitleFallback = false;
    bool posted = false;
};

BOOL CALLBACK enumCloseYtWindowsProc(HWND hwnd, LPARAM lParam) {
    auto* ctx = reinterpret_cast<EnumCloseCtx*>(lParam);
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (ctx->pids.count(pid)) {
        PostMessageW(hwnd, WM_CLOSE, 0, 0);
        ctx->posted = true;
        return TRUE;
    }
    if (ctx->allowTitleFallback && IsWindowVisible(hwnd)) {
        wchar_t cls[64]{};
        wchar_t title[256]{};
        GetClassNameW(hwnd, cls, 64);
        GetWindowTextW(hwnd, title, 256);
        if (wcsstr(cls, L"Chrome_WidgetWin") != nullptr && wcsstr(title, L"YouTube") != nullptr) {
            PostMessageW(hwnd, WM_CLOSE, 0, 0);
            ctx->posted = true;
        }
    }
    return TRUE;
}

std::set<DWORD> collectProcessTree(DWORD rootPid) {
    std::set<DWORD> tree;
    if (rootPid == 0) return tree;
    tree.insert(rootPid);
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return tree;

    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    std::vector<std::pair<DWORD, DWORD>> procs;
    if (Process32FirstW(snap, &pe)) {
        do {
            procs.emplace_back(pe.th32ProcessID, pe.th32ParentProcessID);
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);

    bool added = true;
    while (added) {
        added = false;
        for (const auto& [pid, ppid] : procs) {
            if (tree.count(ppid) && !tree.count(pid)) {
                tree.insert(pid);
                added = true;
            }
        }
    }
    return tree;
}

void closeYouTubeBrowserSession() {
    EnumCloseCtx ctx;
    if (g_ytProcessId != 0) {
        ctx.pids = collectProcessTree(g_ytProcessId);
    }
    ctx.allowTitleFallback = true;
    EnumWindows(enumCloseYtWindowsProc, reinterpret_cast<LPARAM>(&ctx));

    if (g_ytProcessId != 0) {
        HANDLE hRoot = OpenProcess(SYNCHRONIZE | PROCESS_TERMINATE, FALSE, g_ytProcessId);
        if (hRoot) {
            if (WaitForSingleObject(hRoot, 250) == WAIT_TIMEOUT) {
                for (DWORD pid : ctx.pids) {
                    HANDLE hp = OpenProcess(PROCESS_TERMINATE, FALSE, pid);
                    if (hp) {
                        TerminateProcess(hp, 0);
                        CloseHandle(hp);
                    }
                }
            }
            CloseHandle(hRoot);
        }
        g_ytProcessId = 0;
    }
}

bool launchWindowsChromiumLite(const std::string& browserBin,
                               const std::string& url,
                               const std::string& profileDir,
                               const std::string& extDir,
                               bool appKioskMode,
                               bool spoofTvUa,
                               std::string& outError,
                               DWORD* outPid = nullptr) {
    std::string cmdLine = "\"" + browserBin + "\"";
    if (appKioskMode) {
        cmdLine += " --kiosk --app=\"" + url + "\" --edge-kiosk-type=fullscreen";
    } else {
        cmdLine += " --start-fullscreen \"" + url + "\"";
    }
    cmdLine += " --start-fullscreen --no-first-run --no-default-browser-check"
               " --disable-infobars --hide-crash-restore-bubble"
               " --autoplay-policy=no-user-gesture-required"
               " --restore-last-session"
               " --user-data-dir=\"" + profileDir + "\"";
    if (!extDir.empty()) {
        cmdLine += " --load-extension=\"" + extDir + "\"";
    }
    if (spoofTvUa) {
        cmdLine += " --disable-features=UserAgentClientHint"
                   " --user-agent=\"" + std::string(browser::YOUTUBE_TV_USER_AGENT) + "\"";
    }

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    std::wstring wcmd = utf8ToWide(cmdLine);
    if (CreateProcessW(nullptr, wcmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
        if (outPid) *outPid = pi.dwProcessId;
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        return true;
    }
    outError = "Could not launch Browser Engine Lite";
    return false;
}

} // namespace

bool pollBrowserCloseBridge() {
    static bool wsaStarted = false;
    static SOCKET listenSock = INVALID_SOCKET;
    static bool bindFailed = false;
    if (bindFailed) return false;

    if (!wsaStarted) {
        WSADATA wsa{};
        if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
            bindFailed = true;
            return false;
        }
        wsaStarted = true;
    }

    if (listenSock == INVALID_SOCKET) {
        listenSock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (listenSock == INVALID_SOCKET) {
            bindFailed = true;
            return false;
        }
        BOOL yes = TRUE;
        setsockopt(listenSock, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&yes), sizeof(yes));
        u_long nonblock = 1;
        ioctlsocket(listenSock, FIONBIO, &nonblock);

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        addr.sin_port = htons(browser::YT_CLOSE_BRIDGE_PORT);
        if (bind(listenSock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR ||
            listen(listenSock, 8) == SOCKET_ERROR) {
            closesocket(listenSock);
            listenSock = INVALID_SOCKET;
            bindFailed = true;
            return false;
        }
    }

    bool closeRequested = false;
    for (int i = 0; i < 4; ++i) {
        SOCKET clientSock = accept(listenSock, nullptr, nullptr);
        if (clientSock == INVALID_SOCKET) break;

        u_long clientNb = 1;
        ioctlsocket(clientSock, FIONBIO, &clientNb);
        char buf[512]{};
        int n = recv(clientSock, buf, sizeof(buf) - 1, 0);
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
        send(clientSock, resp, static_cast<int>(std::strlen(resp)), 0);
        closesocket(clientSock);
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
    std::string browserBin = findWindowsBrowser();
    if (browserBin.empty()) {
        return launchCommandDetached(url, outError);
    }
    return launchWindowsChromiumLite(browserBin, url, eng.defaultProfileDir, eng.uaExtensionDir, true, false, outError);
}

bool launchYouTubeTV(std::string& outError) {
    auto eng = browser::preparePersistentEngine(getConfigDir());
    std::string browserBin = findWindowsBrowser();
    if (browserBin.empty()) {
        return launchCommandDetached(browser::YOUTUBE_TV_URL, outError);
    }
    return launchWindowsChromiumLite(browserBin, browser::YOUTUBE_TV_URL, eng.youtubeProfileDir,
                                     eng.uaExtensionDir, true, true, outError, &g_ytProcessId);
}

bool launchApp(const AppEntry& app, std::string& outError) {
    if (app.kind == AppKind::YouTubeTV || browser::isYouTubeTvUrl(app.command)) {
        return launchYouTubeTV(outError);
    }
    if (app.kind == AppKind::Browser) {
        auto eng = browser::preparePersistentEngine(getConfigDir());
        std::string url = app.command.empty() ? "https://www.google.com" : app.command;
        std::string browserBin = findWindowsBrowser();
        if (browserBin.empty()) {
            return launchCommandDetached(url, outError);
        }
        return launchWindowsChromiumLite(browserBin, url, eng.defaultProfileDir, eng.uaExtensionDir, false, false, outError);
    }
    if (app.kind == AppKind::Netflix || app.kind == AppKind::PrimeVideo ||
        app.kind == AppKind::JioHotstar || app.kind == AppKind::AppleTV ||
        app.kind == AppKind::Music || app.kind == AppKind::WebKiosk ||
        browser::isWebUrl(app.command)) {
        return launchWebKiosk(app.command, outError);
    }
    return launchCommandDetached(app.command, outError);
}

SystemMetrics querySystemMetrics() {
    SystemMetrics m;
    m.osName = "Microsoft Windows";
    m.arch = "x86_64";

    wchar_t comp[MAX_COMPUTERNAME_LENGTH + 1]{};
    DWORD sz = MAX_COMPUTERNAME_LENGTH + 1;
    if (GetComputerNameW(comp, &sz)) m.hostname = wideToUtf8(comp);
    else m.hostname = "WINDOWS-TV";

    ULARGE_INTEGER avail{}, total{}, freeBytes{};
    if (GetDiskFreeSpaceExW(L"C:\\", &avail, &total, &freeBytes)) {
        m.diskTotalBytes = total.QuadPart;
        m.diskFreeBytes = avail.QuadPart;
        m.diskUsedBytes = total.QuadPart - avail.QuadPart;
    }

    MEMORYSTATUSEX ms{};
    ms.dwLength = sizeof(ms);
    if (GlobalMemoryStatusEx(&ms)) {
        m.ramTotalMB = ms.ullTotalPhys / (1024 * 1024);
        m.ramUsedMB = (ms.ullTotalPhys - ms.ullAvailPhys) / (1024 * 1024);
    }

    m.ipAddress = "127.0.0.1";
    ULONG bufLen = 16384;
    std::vector<BYTE> buf(bufLen);
    auto* addrs = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buf.data());
    if (GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST, nullptr, addrs, &bufLen) == NO_ERROR) {
        for (auto* a = addrs; a; a = a->Next) {
            if (a->OperStatus != IfOperStatusUp || a->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
            for (auto* u = a->FirstUnicastAddress; u; u = u->Next) {
                auto* sa = reinterpret_cast<sockaddr_in*>(u->Address.lpSockaddr);
                if (sa && sa->sin_family == AF_INET) {
                    char ip[64]{};
                    DWORD ipLen = sizeof(ip);
                    if (WSAAddressToStringA(u->Address.lpSockaddr, sizeof(sockaddr_in), nullptr, ip, &ipLen) == 0) {
                        m.ipAddress = ip;
                        break;
                    }
                }
            }
            if (m.ipAddress != "127.0.0.1") break;
        }
    }

    m.wifiSsid = "Windows Network";
    m.wifiConnected = (m.ipAddress != "127.0.0.1");
    return m;
}

void setSystemVolume(int) {
    // System audio slider adjusts internal TV OS audio / OSD cleanly on Windows
}

std::vector<std::pair<std::string, std::string>> scanWifiNetworks() {
    std::vector<std::pair<std::string, std::string>> nets;
    std::string out = runCapture("netsh wlan show networks 2>nul");
    std::istringstream iss(out);
    std::string line;
    while (std::getline(iss, line)) {
        auto pos = line.find("SSID");
        if (pos != std::string::npos && line.find("BSSID") == std::string::npos) {
            auto colon = line.find(':');
            if (colon != std::string::npos) {
                std::string ssid = trim(line.substr(colon + 1));
                if (!ssid.empty()) nets.emplace_back(ssid, "WPA2 · Wi-Fi");
            }
        }
    }
    return nets;
}

bool isPackageInstalled(const std::string& packageId) {
    int rc = 1;
    std::string out = runCapture("winget list --id \"" + packageId + "\" --exact 2>nul", &rc);
    return rc == 0 && out.find(packageId) != std::string::npos;
}

std::vector<StorePackage> getCuratedStoreCatalog() {
    return {
        {"VideoLAN.VLC", "VLC Media Player", "Play movies, streams & IPTV", "Media", "vlc.exe", "VL", SettingIcon::Picture, false, false},
        {"XBMCFoundation.Kodi", "Kodi TV Center", "Full-screen home theater hub", "Media", "kodi.exe", "KD", SettingIcon::Apps, false, false},
        {"Spotify.Spotify", "Spotify Music", "Music & podcasts for TV", "Audio", "spotify.exe", "SP", SettingIcon::Sound, false, false},
        {"Google.Chrome", "Google Chrome", "Browser with kiosk TV support", "Internet", "chrome.exe", "GC", SettingIcon::Network, false, false},
        {"Mozilla.Firefox", "Mozilla Firefox", "Fast open-source browser", "Internet", "firefox.exe", "FX", SettingIcon::Network, false, false},
        {"OBSProject.OBSStudio", "OBS Studio", "Screen capture & streaming", "Media", "obs64.exe", "OB", SettingIcon::Display, false, false},
        {"Valve.Steam", "Steam", "PC & Big Picture TV gaming", "Games", "steam.exe", "ST", SettingIcon::Gamepad, false, false},
        {"GIMP.GIMP", "GIMP Editor", "Image & wallpaper editor", "Graphics", "gimp.exe", "GM", SettingIcon::Wallpaper, false, false},
        {"Plex.Plex", "Plex Media App", "Stream personal movies & TV", "Media", "Plex.exe", "PX", SettingIcon::Display, false, false},
        {"9NBLGGH5FV99", "Windows Store", "Microsoft Store apps", "Store", "ms-windows-store:", "MS", SettingIcon::Apps, false, false}
    };
}

std::vector<StorePackage> searchStorePackages(const std::string& query) {
    std::string q = trim(query);
    if (q.empty()) return getCuratedStoreCatalog();
    std::vector<StorePackage> list;
    std::string out = runCapture("winget search \"" + q + "\" --count 15 2>nul");
    std::istringstream iss(out);
    std::string line;
    bool pastHeader = false;
    while (std::getline(iss, line)) {
        if (line.find("---") != std::string::npos) {
            pastHeader = true;
            continue;
        }
        if (!pastHeader || trim(line).empty()) continue;
        std::istringstream ls(line);
        std::string name, id;
        ls >> name >> id;
        if (id.empty()) id = name;
        StorePackage sp;
        sp.id = id;
        sp.name = name;
        sp.summary = "Windows Winget package";
        sp.category = "Winget";
        sp.launchCmd = name;
        sp.badge = name.substr(0, std::min<size_t>(2, name.size()));
        list.push_back(std::move(sp));
    }
    if (list.empty()) return getCuratedStoreCatalog();
    return list;
}

bool installStorePackage(const std::string& packageId, std::string& outLog) {
    int rc = 1;
    outLog = runCapture("winget install --id \"" + packageId +
        "\" --exact --accept-package-agreements --accept-source-agreements --silent 2>&1", &rc);
    return rc == 0;
}

std::string runShellCommand(const std::string& cmd, const std::string& cwd, std::string& outNewCwd) {
    outNewCwd = cwd;
    std::string t = trim(cmd);
    if (t.rfind("cd ", 0) == 0 || t == "cd") {
        std::string target = t.size() > 3 ? trim(t.substr(3)) : getHomeDir();
        fs::path next = fs::path(target).is_absolute() ? fs::path(target) : fs::path(cwd) / target;
        std::error_code ec;
        fs::path canon = fs::canonical(next, ec);
        if (!ec && fs::is_directory(canon, ec)) {
            outNewCwd = canon.string();
            return "";
        }
        return "cd: directory not found: " + target + "\n";
    }
    std::string full = "cd /d \"" + cwd + "\" && " + cmd + " 2>&1";
    return runCapture(full);
}

} // namespace tvos::platform
