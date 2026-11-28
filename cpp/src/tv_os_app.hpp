#pragma once

#include "renderer.hpp"
#include "types.hpp"
#include <SDL.h>
#include <cstdint>
#include <functional>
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
    void rebuildApps();
    void rebuildWallpapers();
    void applyCurrentWallpaper();
    void refreshMetrics();
    void buildSettingsRows();

    void onKeyDown(SDL_Keycode key, SDL_Keymod mod);
    void onTextInput(const std::string& text);

    void handleHomeKey(SDL_Keycode key);
    void handleSettingsKey(SDL_Keycode key);
    void handleStoreKey(SDL_Keycode key);
    void handleTerminalKey(SDL_Keycode key);
    void handleFilesKey(SDL_Keycode key);
    void handleModalKey(SDL_Keycode key);

    void activateHomeSelection();
    void launchSelectedApp(int index);
    void activateSettingsRow(SettingRow& row, int dir);

    void executeTerminalLine(const std::string& line);
    void appendTerminalLine(const std::string& line);

    void refreshStoreResults();
    void installFocusedStorePackage();

    void loadDirectory(const std::string& path);

    void showConfirmModal(const std::string& question, const std::string& confirmLabel,
                          std::function<void()> onConfirm);
    void showToast(const std::string& msg);
    void triggerBoot();
    void resetToDefaults();

    void renderHome();
    void renderSettings();
    void renderStoreWindow();
    void renderTerminalWindow();
    void renderFilesWindow();
    void renderModal();
    void renderToast();
    void renderBootSplash();

    float textZoom() const;
    Color accentColor() const;

    Renderer& ren_;
    AppState state_;
    SystemMetrics metrics_;

    // Boot & spin animations
    float bootTimer_ = 0.0f;
    bool bootDone_ = false;
    float spinTime_ = 0.0f;

    // Exit flag (STRICTLY only set via Settings -> System -> Close app -> Confirm)
    bool quitConfirmed_ = false;

    ActiveScreen screen_ = ActiveScreen::Home;

    // Home state
    HomeZone homeZone_ = HomeZone::Dock;
    int topBtnIndex_ = 2; // 0: Storage, 1: Wi-Fi, 2: Settings
    int dockIndex_ = 0;
    float dockScrollX_ = 0.0f;
    float dockTargetScrollX_ = 0.0f;
    float hnAnimTimer_ = 1.0f;
    int launchAnimIndex_ = -1;
    float launchAnimTimer_ = 0.0f;
    std::vector<AppEntry> apps_;
    uint64_t lastCustomAppsMTime_ = 0;
    float syncPollTimer_ = 0.0f;
    float metricsPollTimer_ = 0.0f;

    // Wallpapers
    std::vector<WallpaperEntry> wallpapers_;

    // Settings state
    struct CategoryDef {
        std::string name;
        SettingIcon icon;
    };
    std::vector<CategoryDef> settingsCategories_;
    int settingsCatIndex_ = 0;
    SettingsFocusZone settingsZone_ = SettingsFocusZone::Sidebar;
    int settingsRowIndex_ = 0;
    float settingsScrollY_ = 0.0f;
    std::vector<SettingRow> settingsRows_;
    std::string busyConnecting_;
    float busyTimer_ = 0.0f;
    std::function<void()> busyDone_;

    // Store state (#win)
    std::vector<StorePackage> storeCatalog_;
    std::string storeSearchQuery_;
    bool storeSearchFocused_ = false;
    int storeIndex_ = 0;
    int storeScrollRow_ = 0;

    // Terminal state (#win #tm)
    std::vector<std::string> termLines_;
    std::string termInput_;
    std::string termCwd_;
    std::vector<std::string> termHistory_;
    int termHistoryIndex_ = -1;
    int termScrollOffset_ = 0;

    // Files state (#win)
    std::string filesCwd_;
    std::vector<FileEntryItem> fileItems_;
    int filesIndex_ = 0;
    int filesScroll_ = 0;

    // Modal state (#modal)
    bool modalOpen_ = false;
    std::string modalQuestion_;
    std::string modalConfirmLabel_ = "Confirm";
    int modalBtnIndex_ = 0;
    std::function<void()> modalOnConfirm_;

    // Toast state (#toast)
    std::string toastMsg_;
    float toastTimer_ = 0.0f;
};

} // namespace tvos
