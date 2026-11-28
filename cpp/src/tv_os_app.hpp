#pragma once

#include "renderer.hpp"
#include "types.hpp"
#include <SDL.h>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace tvos {

enum class ActiveScreen {
    Home,
    Settings,
    Store,
    Terminal,
    Files
};

enum class HomeZone {
    TopBar,
    Dock
};

enum class SettingsFocusZone {
    Sidebar,
    Rows
};

struct FileEntryItem {
    std::string name;
    std::string fullPath;
    bool isDir = false;
    uint64_t sizeBytes = 0;
};

class TVOSApp {
public:
    explicit TVOSApp(Renderer& renderer);

    void handleEvent(const SDL_Event& ev);
    void update(float dt);
    void render();

    bool shouldQuit() const { return quitConfirmed_; }

private:
    // Initialization & refresh
    void rebuildApps();
    void rebuildWallpapers();
    void applyCurrentWallpaper();
    void refreshMetrics();
    void buildSettingsRows();

    // Navigation & actions
    void onKeyDown(SDL_Keycode key, SDL_Keymod mod);
    void onTextInput(const std::string& text);

    void handleHomeKey(SDL_Keycode key);
    void handleSettingsKey(SDL_Keycode key);
    void handleStoreKey(SDL_Keycode key);
    void handleTerminalKey(SDL_Keycode key);
    void handleFilesKey(SDL_Keycode key);
    void handleModalKey(SDL_Keycode key);

    void activateHomeSelection();
    void launchSelectedApp(const AppEntry& app);
    void activateSettingsRow(SettingRow& row, int dir);

    // Terminal helpers
    void executeTerminalLine(const std::string& line);
    void appendTerminalLine(const std::string& line);

    // Store helpers
    void refreshStoreResults();
    void installFocusedStorePackage();

    // Files helpers
    void loadDirectory(const std::string& path);

    // Modal & Toast
    void showConfirmModal(const std::string& title, const std::string& body,
                          const std::string& confirmLabel, std::function<void()> onConfirm);
    void showToast(const std::string& msg);

    // Rendering helpers
    void renderHome();
    void renderSettings();
    void renderStore();
    void renderTerminal();
    void renderFiles();
    void renderModal();
    void renderToast();
    void renderBootSplash();

    Color accentColor() const;

    Renderer& ren_;
    AppState state_;
    SystemMetrics metrics_;

    // Boot animation
    float bootTimer_ = 0.0f;
    bool bootDone_ = false;

    // Exit flag (STRICTLY only set via Settings -> System -> Close app -> Confirm)
    bool quitConfirmed_ = false;

    ActiveScreen screen_ = ActiveScreen::Home;

    // Home state
    HomeZone homeZone_ = HomeZone::Dock;
    int topBtnIndex_ = 2; // 0: Storage, 1: Wi-Fi, 2: Settings
    int dockIndex_ = 0;
    float dockScrollX_ = 0.0f;
    float dockTargetScrollX_ = 0.0f;
    std::vector<AppEntry> apps_;
    uint64_t lastCustomAppsMTime_ = 0;
    float syncPollTimer_ = 0.0f;
    float metricsPollTimer_ = 0.0f;

    // Wallpapers
    std::vector<WallpaperEntry> wallpapers_;

    // Settings state
    std::vector<std::string> settingsCategories_;
    int settingsCatIndex_ = 0;
    SettingsFocusZone settingsZone_ = SettingsFocusZone::Sidebar;
    int settingsRowIndex_ = 0;
    float settingsScrollY_ = 0.0f;
    std::vector<SettingRow> settingsRows_;

    // Store state
    std::vector<StorePackage> storeCatalog_;
    std::string storeSearchQuery_;
    bool storeSearchFocused_ = false;
    int storeIndex_ = 0;
    int storeScrollRow_ = 0;
    std::string storeStatusMsg_;

    // Terminal state
    std::vector<std::string> termLines_;
    std::string termInput_;
    std::string termCwd_;
    std::vector<std::string> termHistory_;
    int termHistoryIndex_ = -1;
    int termScrollOffset_ = 0;

    // Files state
    std::string filesCwd_;
    std::vector<FileEntryItem> fileItems_;
    int filesIndex_ = 0;
    int filesScroll_ = 0;

    // Modal state
    bool modalOpen_ = false;
    std::string modalTitle_;
    std::string modalBody_;
    std::string modalConfirmLabel_ = "Confirm";
    int modalBtnIndex_ = 0; // 0: Cancel, 1: Confirm
    std::function<void()> modalOnConfirm_;

    // Toast state
    std::string toastMsg_;
    float toastTimer_ = 0.0f;
};

} // namespace tvos
