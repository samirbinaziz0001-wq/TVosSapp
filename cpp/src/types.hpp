#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace tvos {

struct Color {
    uint8_t r = 255;
    uint8_t g = 255;
    uint8_t b = 255;
    uint8_t a = 255;
};

enum class AppKind {
    YouTubeTV,
    Store,
    Terminal,
    Browser,
    Files,
    Music,
    WebKiosk,
    NativeOS,
    CustomTerminal
};

struct AppEntry {
    std::string id;
    std::string name;
    std::string command;
    std::string category;
    std::string badge;
    AppKind kind = AppKind::NativeOS;
    Color bgTop{58, 74, 102, 255};
    Color bgBottom{29, 38, 56, 255};
    Color textColor{255, 255, 255, 255};
    bool pinned = true;
    bool fromDesktopFile = false;
    bool fromTerminal = false;
};

struct WallpaperEntry {
    std::string id;
    std::string name;
    std::string path; // empty = procedural built-in theme
    bool isProcedural = true;
    Color c1{11, 26, 18, 255};
    Color c2{59, 76, 255, 255};
    Color c3{22, 199, 176, 255};
};

struct StorePackage {
    std::string id;        // apt package name or winget id
    std::string name;
    std::string summary;
    std::string category;
    std::string launchCmd; // command to launch after install
    std::string badge;
    bool installed = false;
    bool installing = false;
};

struct SystemMetrics {
    std::string osName;
    std::string hostname;
    std::string arch;
    std::string ipAddress;
    std::string wifiSsid;
    bool wifiConnected = false;
    uint64_t diskTotalBytes = 0;
    uint64_t diskUsedBytes = 0;
    uint64_t diskFreeBytes = 0;
    uint64_t ramTotalMB = 0;
    uint64_t ramUsedMB = 0;
};

struct AppState {
    // Toggles
    bool wifi = true;
    bool bluetooth = true;
    bool hdr = true;
    bool gameMode = false;
    bool motionSmooth = false;
    bool nightLight = false;
    bool dolbyAtmos = true;
    bool nightSound = true;
    bool navSounds = true;
    bool autoUpdate = true;
    bool openLastApp = false;
    bool unknownSources = true;
    bool highContrast = false;
    bool reduceMotion = false;
    bool screenReader = false;
    bool captions = false;
    bool personalizedAds = false;
    bool usageData = true;
    bool mic = true;
    bool camera = false;
    bool pinLock = false;
    bool hdmiCec = true;
    bool wakeOnNet = true;
    bool showAllSystemApps = true;

    // Sliders (0..100)
    int brightness = 88;
    int contrast = 50;
    int colorLevel = 50;
    int sharpness = 30;
    int volume = 65;
    int balance = 50;
    int warmth = 40;
    int overscan = 0;

    // Option selectors
    std::string dns = "Automatic";
    std::string resolution = "Native Fullscreen";
    std::string refreshRate = "60 Hz";
    std::string aspectRatio = "Auto";
    std::string screenSaver = "Off";
    std::string pictureMode = "Standard";
    std::string soundOutput = "System Audio";
    std::string soundMode = "Standard";
    std::string downloadLimit = "No limit";
    std::string textSize = "Medium";
    std::string accent = "Indigo";
    std::string parental = "Off";
    std::string language = "English";
    std::string clockFormat = "12-hour";
    std::string onPowerUp = "Home";
    std::string sleepTimer = "Off";

    // Wallpaper
    std::string wallpaperId = "emerald_aurora";
    std::string customWallpaperPath;

    // Network connected
    std::string connectedWifi = "HomeFiber_5G";
    std::string connectedBt = "Soundbar S90";
};

enum class SettingRowType {
    Toggle,
    Slider,
    Option,
    Action,
    Info,
    NetworkItem,
    StorageBar,
    WallpaperItem
};

struct SettingRow {
    SettingRowType type = SettingRowType::Action;
    std::string key;
    std::string label;
    std::string description;
    std::string valueText;
    int* intPtr = nullptr;
    bool* boolPtr = nullptr;
    std::string* strPtr = nullptr;
    std::vector<std::string> options;
    bool danger = false;
    int signalStrength = 0;
    bool connected = false;
    std::function<void()> onAction;
};

} // namespace tvos
