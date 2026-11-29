#pragma once

#include "types.hpp"
#include <string>
#include <vector>

namespace tvos::platform {

// Config & data paths
std::string getConfigDir();
std::string getHomeDir();

// App discovery (Debian .desktop files / Windows Start Menu & App Paths)
std::vector<AppEntry> discoverInstalledApps();

// Wallpaper discovery (~/Pictures, /usr/share/backgrounds, Windows Pictures/Wallpapers)
std::vector<WallpaperEntry> discoverLocalWallpapers();

// Launching apps
bool launchApp(const AppEntry& app, std::string& outError);
bool launchYouTubeTV(std::string& outError);
bool launchWebKiosk(const std::string& url, std::string& outError);
bool launchCommandDetached(const std::string& command, std::string& outError);
bool pollBrowserCloseBridge();

// System metrics & live hardware controls
SystemMetrics querySystemMetrics();
void setSystemVolume(int percent);
std::vector<std::pair<std::string, std::string>> scanWifiNetworks();

// Package store (Debian apt/flatpak or Windows winget)
std::vector<StorePackage> getCuratedStoreCatalog();
std::vector<StorePackage> searchStorePackages(const std::string& query);
bool installStorePackage(const std::string& packageId, std::string& outLog);
bool isPackageInstalled(const std::string& packageId);

// Interactive shell command execution for built-in Terminal
std::string runShellCommand(const std::string& cmd, const std::string& cwd, std::string& outNewCwd);

} // namespace tvos::platform
