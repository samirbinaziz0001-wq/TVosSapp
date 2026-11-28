#pragma once

#include "types.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace tvos::config {

std::string settingsFilePath();
std::string customAppsFilePath();
std::string hiddenAppsFilePath();

void loadSettings(AppState& state);
void saveSettings(const AppState& state);

std::vector<AppEntry> loadCustomApps();
void saveCustomApps(const std::vector<AppEntry>& apps);
bool addCustomApp(const std::string& name, const std::string& command, const std::string& badge = "");
bool removeCustomApp(const std::string& nameOrId);

std::vector<std::string> loadHiddenAppIds();
void saveHiddenAppIds(const std::vector<std::string>& ids);

// Returns a monotonically changing stamp for custom apps file so external terminal edits auto-sync
uint64_t getCustomAppsMTime();

} // namespace tvos::config
