#pragma once

#include "types.hpp"
#include <SDL.h>
#include <SDL_ttf.h>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace tvos {

enum class FontKind {
    Regular,
    Bold,
    Light,
    Mono
};

class Renderer {
public:
    Renderer(SDL_Window* window, int width, int height);
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    void resize(int width, int height);
    int width() const { return w_; }
    int height() const { return h_; }
    float scale() const { return std::min(w_ / 1920.0f, h_ / 1080.0f); }

    void beginFrame();
    void endFrame();

    // Wallpaper management
    void setProceduralWallpaper(const WallpaperEntry& wp);
    bool setImageWallpaper(const std::string& path);
    void renderWallpaper(float brightness01, bool nightLight, int warmth0100);

    // Primitives
    void fillRect(int x, int y, int w, int h, Color c);
    void fillRoundedRect(int x, int y, int w, int h, int radius, Color c);
    void strokeRoundedRect(int x, int y, int w, int h, int radius, int thickness, Color c);
    void fillGlassCard(int x, int y, int w, int h, int radius, Color fill, Color border, bool focused, Color accent, int glowPad = 6);
    void fillGradientRoundedRect(int x, int y, int w, int h, int radius, Color top, Color bottom);
    void fillCircle(int cx, int cy, int r, Color c);
    void strokeCircle(int cx, int cy, int r, int thickness, Color c);
    void drawLine(int x1, int y1, int x2, int y2, Color c);

    // Text
    void drawText(const std::string& text, int x, int y, int sizePx, Color c,
                  FontKind kind = FontKind::Regular, int alignX = 0, int alignY = 0, int maxWidth = 0);
    int measureTextWidth(const std::string& text, int sizePx, FontKind kind = FontKind::Regular);
    int lineHeight(int sizePx, FontKind kind = FontKind::Regular);

    // Clipping
    void pushClip(int x, int y, int w, int h);
    void popClip();

    // Vector / geometric icons
    void drawIconStorage(int cx, int cy, int size, Color c);
    void drawIconWifi(int cx, int cy, int size, Color c, int bars = 4);
    void drawIconSettings(int cx, int cy, int size, Color c);
    void drawIconYouTube(int cx, int cy, int size);
    void drawIconStore(int cx, int cy, int size, Color c);
    void drawIconTerminal(int cx, int cy, int size, Color c);
    void drawIconBrowser(int cx, int cy, int size, Color c);
    void drawIconFiles(int cx, int cy, int size, Color c);
    void drawIconMusic(int cx, int cy, int size, Color c);
    void drawIconPower(int cx, int cy, int size, Color c);

    SDL_Renderer* sdl() { return ren_; }

private:
    TTF_Font* getFont(FontKind kind, int sizePx);
    std::string findFontPath(FontKind kind) const;

    struct CachedText {
        SDL_Texture* tex = nullptr;
        int w = 0;
        int h = 0;
        uint64_t lastUsedFrame = 0;
    };

    SDL_Window* win_ = nullptr;
    SDL_Renderer* ren_ = nullptr;
    int w_ = 1920;
    int h_ = 1080;
    uint64_t frame_ = 0;

    SDL_Texture* wpTexture_ = nullptr;
    int wpTexW_ = 0;
    int wpTexH_ = 0;
    std::string currentWpKey_;

    std::string regularFontPath_;
    std::string boldFontPath_;
    std::string lightFontPath_;
    std::string monoFontPath_;

    std::unordered_map<uint64_t, TTF_Font*> fonts_;
    std::unordered_map<std::string, CachedText> textCache_;
};

} // namespace tvos
