#pragma once

#include "types.hpp"
#include <SDL.h>
#include <SDL_ttf.h>
#include <algorithm>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace tvos {

enum class FontKind {
    OutfitLight,
    OutfitRegular,
    OutfitMedium,
    OutfitSemiBold,
    BebasNeue,
    UiRegular,
    UiSemiBold,
    Mono
};

struct GradientStop {
    float pos = 0.0f;
    Color col;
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

    // Exact CSS scales from TV_OS_33b42445.html:
    // #home: font-size: min(.078125vw, .1388889vh) -> 1em = 1px @ 1280x720, 1.5px @ 1920x1080
    float homeUnit() const { return std::min(w_ / 1280.0f, h_ / 720.0f); }
    // html: font-size: calc(clamp(13px, 1.3vw, 24px) * var(--z))
    float rem(float z = 1.0f) const { return std::clamp(w_ * 0.013f, 13.0f, 24.0f) * z; }

    void beginFrame();
    void endFrame();

    // Wallpaper management
    bool setEmbeddedOriginalWallpaper();
    bool setImageWallpaper(const std::string& path);
    void setProceduralWallpaper(const WallpaperEntry& wp);
    void renderWallpaper(bool settingsBackdrop, float brightness01, bool nightLight, int warmth0100);

    // Primitives (cached anti-aliased surfaces where appropriate)
    void fillRect(int x, int y, int w, int h, Color c);
    void fillRoundedRect(int x, int y, int w, int h, int radius, Color c);
    void strokeRoundedRect(int x, int y, int w, int h, int radius, int thickness, Color c);
    void fillGlassCard(int x, int y, int w, int h, int radius, Color fill, Color border,
                       bool focused, Color accent, int borderPx = 1, int focusBorderPx = 2);
    void fillGradientRoundedRect(int x, int y, int w, int h, int radius,
                                 const std::vector<GradientStop>& stops, float angleDeg);
    void fillCircle(int cx, int cy, int r, Color c);
    void strokeCircle(int cx, int cy, int r, int thickness, Color c);
    void drawLine(int x1, int y1, int x2, int y2, Color c);
    void drawThickLine(float x1, float y1, float x2, float y2, float thickness, Color c);
    void drawConicRing(int cx, int cy, int outerR, int innerR, float angleDeg, Color accent);

    // Text
    void drawText(const std::string& text, int x, int y, int sizePx, Color c,
                  FontKind kind = FontKind::UiRegular, int alignX = 0, int alignY = 0, int maxWidth = 0);
    void drawSpacedText(const std::string& text, int x, int y, int sizePx, Color c,
                        FontKind kind, float letterSpacingPx, int alignX = 0, int alignY = 0);
    void drawRainbowText(const std::string& text, int x, int y, int sizePx, FontKind kind,
                         int alignX = 0, int alignY = 0);
    int measureTextWidth(const std::string& text, int sizePx, FontKind kind = FontKind::UiRegular);
    int measureSpacedTextWidth(const std::string& text, int sizePx, FontKind kind, float letterSpacingPx);
    int lineHeight(int sizePx, FontKind kind = FontKind::UiRegular);

    // Clipping
    void pushClip(int x, int y, int w, int h);
    void popClip();

    // Exact SVG Home icons
    void drawIconUsbStorage(int cx, int cy, int size, Color c);
    void drawIconWifi(int cx, int cy, int size, Color c, int bars = 4);
    void drawIconSettingsDashed(int cx, int cy, int size, Color c);
    void drawIconYouTube(int cx, int cy, int widthPx);
    void drawPrimeSmile(int cx, int cy, int widthPx, Color c);
    void drawFourPointStar(int cx, int cy, int radiusPx, Color c);
    void drawIconStoreBag(int cx, int cy, int size, Color c);

    // Crisp vector Settings icons
    void drawSettingIcon(SettingIcon icon, int cx, int cy, int size, Color c);

    SDL_Renderer* sdl() { return ren_; }

private:
    TTF_Font* getFont(FontKind kind, int sizePx);
    std::string findSystemFontPath(FontKind kind) const;
    SDL_Texture* getOrBuildTexture(const std::string& key, int w, int h,
                                   const std::function<void(std::vector<uint32_t>&)>& painter);

    struct CachedTex {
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

    std::string uiRegularPath_;
    std::string uiBoldPath_;
    std::string monoPath_;

    std::unordered_map<uint64_t, TTF_Font*> fonts_;
    std::unordered_map<std::string, CachedTex> texCache_;
};

} // namespace tvos
