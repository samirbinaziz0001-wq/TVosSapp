#include "renderer.hpp"

#include <SDL_image.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <vector>

namespace fs = std::filesystem;

namespace tvos {

namespace {

int clampByte(float v) {
    if (v < 0.0f) return 0;
    if (v > 255.0f) return 255;
    return static_cast<int>(v + 0.5f);
}

std::string firstExistingFile(const std::vector<std::string>& paths) {
    std::error_code ec;
    for (const auto& p : paths) {
        if (!p.empty() && fs::exists(p, ec) && fs::is_regular_file(p, ec)) {
            return p;
        }
    }
    return "";
}

} // namespace

Renderer::Renderer(SDL_Window* window, int width, int height)
    : win_(window), w_(width), h_(height) {
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    ren_ = SDL_CreateRenderer(win_, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren_) {
        ren_ = SDL_CreateRenderer(win_, -1, SDL_RENDERER_SOFTWARE);
    }
    SDL_SetRenderDrawBlendMode(ren_, SDL_BLENDMODE_BLEND);

    regularFontPath_ = findFontPath(FontKind::Regular);
    boldFontPath_ = findFontPath(FontKind::Bold);
    lightFontPath_ = findFontPath(FontKind::Light);
    monoFontPath_ = findFontPath(FontKind::Mono);
}

Renderer::~Renderer() {
    if (wpTexture_) SDL_DestroyTexture(wpTexture_);
    for (auto& kv : textCache_) {
        if (kv.second.tex) SDL_DestroyTexture(kv.second.tex);
    }
    for (auto& kv : fonts_) {
        if (kv.second) TTF_CloseFont(kv.second);
    }
    if (ren_) SDL_DestroyRenderer(ren_);
}

void Renderer::resize(int width, int height) {
    w_ = std::max(640, width);
    h_ = std::max(480, height);
}

void Renderer::beginFrame() {
    ++frame_;
    SDL_SetRenderDrawColor(ren_, 6, 8, 19, 255);
    SDL_RenderClear(ren_);

    // Prune stale text cache entries periodically
    if (textCache_.size() > 600) {
        for (auto it = textCache_.begin(); it != textCache_.end();) {
            if (frame_ - it->second.lastUsedFrame > 300) {
                if (it->second.tex) SDL_DestroyTexture(it->second.tex);
                it = textCache_.erase(it);
            } else {
                ++it;
            }
        }
    }
}

void Renderer::endFrame() {
    SDL_RenderPresent(ren_);
}

std::string Renderer::findFontPath(FontKind kind) const {
#ifdef _WIN32
    if (kind == FontKind::Bold) {
        return firstExistingFile({
            "assets/fonts/Inter-Bold.ttf",
            "C:\\Windows\\Fonts\\segoeuib.ttf",
            "C:\\Windows\\Fonts\\arialbd.ttf",
            "C:\\Windows\\Fonts\\seguisb.ttf"
        });
    }
    if (kind == FontKind::Light) {
        return firstExistingFile({
            "assets/fonts/Inter-Light.ttf",
            "C:\\Windows\\Fonts\\segoeuil.ttf",
            "C:\\Windows\\Fonts\\segoeui.ttf",
            "C:\\Windows\\Fonts\\arial.ttf"
        });
    }
    if (kind == FontKind::Mono) {
        return firstExistingFile({
            "assets/fonts/JetBrainsMono-Regular.ttf",
            "C:\\Windows\\Fonts\\consola.ttf",
            "C:\\Windows\\Fonts\\lucon.ttf"
        });
    }
    return firstExistingFile({
        "assets/fonts/Inter-Regular.ttf",
        "C:\\Windows\\Fonts\\segoeui.ttf",
        "C:\\Windows\\Fonts\\arial.ttf"
    });
#else
    if (kind == FontKind::Bold) {
        return firstExistingFile({
            "/usr/share/tvossapp/fonts/Sans-Bold.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
            "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf",
            "/usr/share/fonts/truetype/noto/NotoSans-Bold.ttf",
            "/usr/share/fonts/truetype/freefont/FreeSansBold.ttf"
        });
    }
    if (kind == FontKind::Light) {
        return firstExistingFile({
            "/usr/share/tvossapp/fonts/Sans-Light.ttf",
            "/usr/share/fonts/truetype/noto/NotoSans-Light.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans-ExtraLight.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
            "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf"
        });
    }
    if (kind == FontKind::Mono) {
        return firstExistingFile({
            "/usr/share/fonts/truetype/jetbrains-mono/JetBrainsMono-Regular.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
            "/usr/share/fonts/truetype/liberation/LiberationMono-Regular.ttf",
            "/usr/share/fonts/truetype/noto/NotoSansMono-Regular.ttf"
        });
    }
    return firstExistingFile({
        "/usr/share/tvossapp/fonts/Sans-Regular.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
        "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/truetype/freefont/FreeSans.ttf"
    });
#endif
}

TTF_Font* Renderer::getFont(FontKind kind, int sizePx) {
    int pt = std::clamp(sizePx, 8, 180);
    uint64_t key = (static_cast<uint64_t>(kind) << 16) | static_cast<uint64_t>(pt);
    auto it = fonts_.find(key);
    if (it != fonts_.end()) return it->second;

    const std::string& p =
        kind == FontKind::Bold ? boldFontPath_ :
        kind == FontKind::Light ? lightFontPath_ :
        kind == FontKind::Mono ? monoFontPath_ : regularFontPath_;

    TTF_Font* f = nullptr;
    if (!p.empty()) {
        f = TTF_OpenFont(p.c_str(), pt);
    }
    if (!f && !regularFontPath_.empty()) {
        f = TTF_OpenFont(regularFontPath_.c_str(), pt);
    }
    fonts_[key] = f;
    return f;
}

void Renderer::setProceduralWallpaper(const WallpaperEntry& wp) {
    std::string key = "proc:" + wp.id;
    if (currentWpKey_ == key && wpTexture_) return;
    currentWpKey_ = key;

    if (wpTexture_) {
        SDL_DestroyTexture(wpTexture_);
        wpTexture_ = nullptr;
    }

    const int tw = 480;
    const int th = 270;
    wpTexW_ = tw;
    wpTexH_ = th;

    std::vector<uint32_t> pixels(static_cast<size_t>(tw) * th);
    for (int y = 0; y < th; ++y) {
        float ny = static_cast<float>(y) / static_cast<float>(th - 1);
        for (int x = 0; x < tw; ++x) {
            float nx = static_cast<float>(x) / static_cast<float>(tw - 1);

            // Base atmospheric gradient + 3 soft radial light blobs
            float r = wp.c1.r * (1.0f - 0.35f * ny) + 6.0f;
            float g = wp.c1.g * (1.0f - 0.35f * ny) + 8.0f;
            float b = wp.c1.b * (1.0f - 0.25f * ny) + 12.0f;

            auto addBlob = [&](float bx, float by, float rad, Color col, float strength) {
                float dx = (nx - bx) * 1.6f;
                float dy = (ny - by);
                float d2 = (dx * dx + dy * dy) / (rad * rad);
                float w = std::exp(-d2 * 2.4f) * strength;
                r += col.r * w;
                g += col.g * w;
                b += col.b * w;
            };

            addBlob(0.18f, 0.22f, 0.55f, wp.c2, 0.58f);
            addBlob(0.84f, 0.30f, 0.50f, wp.c3, 0.52f);
            addBlob(0.48f, 0.92f, 0.55f, wp.c2, 0.34f);

            // Subtle cinema vignette
            float vx = nx - 0.5f;
            float vy = ny - 0.5f;
            float vig = 1.0f - 0.42f * (vx * vx + vy * vy) * 2.0f;
            vig = std::clamp(vig, 0.45f, 1.0f);

            uint8_t R = static_cast<uint8_t>(clampByte(r * vig));
            uint8_t G = static_cast<uint8_t>(clampByte(g * vig));
            uint8_t B = static_cast<uint8_t>(clampByte(b * vig));
            pixels[static_cast<size_t>(y) * tw + x] = (255u << 24) | (static_cast<uint32_t>(R) << 16) |
                                                     (static_cast<uint32_t>(G) << 8) | static_cast<uint32_t>(B);
        }
    }

    wpTexture_ = SDL_CreateTexture(ren_, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, tw, th);
    if (wpTexture_) {
        SDL_UpdateTexture(wpTexture_, nullptr, pixels.data(), tw * static_cast<int>(sizeof(uint32_t)));
        SDL_SetTextureScaleMode(wpTexture_, SDL_ScaleModeLinear);
    }
}

bool Renderer::setImageWallpaper(const std::string& path) {
    std::string key = "img:" + path;
    if (currentWpKey_ == key && wpTexture_) return true;

    SDL_Texture* tex = IMG_LoadTexture(ren_, path.c_str());
    if (!tex) return false;

    if (wpTexture_) SDL_DestroyTexture(wpTexture_);
    wpTexture_ = tex;
    currentWpKey_ = key;
    SDL_QueryTexture(wpTexture_, nullptr, nullptr, &wpTexW_, &wpTexH_);
    SDL_SetTextureScaleMode(wpTexture_, SDL_ScaleModeLinear);
    return true;
}

void Renderer::renderWallpaper(float brightness01, bool nightLight, int warmth0100) {
    if (wpTexture_ && wpTexW_ > 0 && wpTexH_ > 0) {
        // Aspect-fill (cover)
        float srcAspect = static_cast<float>(wpTexW_) / static_cast<float>(wpTexH_);
        float dstAspect = static_cast<float>(w_) / static_cast<float>(h_);
        SDL_Rect dst{0, 0, w_, h_};
        if (srcAspect > dstAspect) {
            int scaledW = static_cast<int>(h_ * srcAspect);
            dst = {(w_ - scaledW) / 2, 0, scaledW, h_};
        } else {
            int scaledH = static_cast<int>(w_ / srcAspect);
            dst = {0, (h_ - scaledH) / 2, w_, scaledH};
        }
        SDL_RenderCopy(ren_, wpTexture_, nullptr, &dst);
    }

    // Subtle legibility scrim (bottom + left, matching original .hv)
    int scrimH = static_cast<int>(h_ * 0.44f);
    for (int i = 0; i < 24; ++i) {
        float t = static_cast<float>(i) / 23.0f;
        uint8_t a = static_cast<uint8_t>(t * t * 145.0f);
        int y0 = h_ - scrimH + (scrimH * i) / 24;
        int sliceH = (scrimH / 24) + 2;
        fillRect(0, y0, w_, sliceH, {0, 0, 0, a});
    }

    // Night light warm overlay
    if (nightLight && warmth0100 > 0) {
        uint8_t wa = static_cast<uint8_t>(std::clamp(warmth0100, 0, 100) * 0.85f);
        fillRect(0, 0, w_, h_, {255, 136, 36, wa});
    }

    // Brightness dim overlay
    float dimFrac = std::clamp(1.0f - brightness01, 0.0f, 0.72f);
    if (dimFrac > 0.01f) {
        fillRect(0, 0, w_, h_, {0, 0, 0, static_cast<uint8_t>(dimFrac * 255.0f)});
    }
}

void Renderer::fillRect(int x, int y, int w, int h, Color c) {
    if (w <= 0 || h <= 0 || c.a == 0) return;
    SDL_SetRenderDrawColor(ren_, c.r, c.g, c.b, c.a);
    SDL_Rect r{x, y, w, h};
    SDL_RenderFillRect(ren_, &r);
}

void Renderer::fillRoundedRect(int x, int y, int w, int h, int radius, Color c) {
    if (w <= 0 || h <= 0 || c.a == 0) return;
    int r = std::min(radius, std::min(w, h) / 2);
    if (r <= 1) {
        fillRect(x, y, w, h, c);
        return;
    }

    SDL_SetRenderDrawColor(ren_, c.r, c.g, c.b, c.a);
    // Center body
    SDL_Rect mid{x, y + r, w, h - 2 * r};
    if (mid.h > 0) SDL_RenderFillRect(ren_, &mid);

    // Top & bottom rounded caps via scanlines
    for (int dy = 0; dy < r; ++dy) {
        float fy = static_cast<float>(r - dy) - 0.5f;
        float dx = std::sqrt(std::max(0.0f, static_cast<float>(r * r) - fy * fy));
        int inset = r - static_cast<int>(dx + 0.5f);
        int spanW = w - 2 * inset;
        if (spanW > 0) {
            SDL_RenderDrawLine(ren_, x + inset, y + dy, x + inset + spanW - 1, y + dy);
            SDL_RenderDrawLine(ren_, x + inset, y + h - 1 - dy, x + inset + spanW - 1, y + h - 1 - dy);
        }
    }
}

void Renderer::strokeRoundedRect(int x, int y, int w, int h, int radius, int thickness, Color c) {
    if (w <= 0 || h <= 0 || thickness <= 0 || c.a == 0) return;
    int r = std::min(radius, std::min(w, h) / 2);
    SDL_SetRenderDrawColor(ren_, c.r, c.g, c.b, c.a);

    for (int t = 0; t < thickness; ++t) {
        int rx = x + t;
        int ry = y + t;
        int rw = w - 2 * t;
        int rh = h - 2 * t;
        int rr = std::max(1, r - t);
        if (rw <= 2 || rh <= 2) break;

        // Straight edges
        SDL_RenderDrawLine(ren_, rx + rr, ry, rx + rw - rr - 1, ry);
        SDL_RenderDrawLine(ren_, rx + rr, ry + rh - 1, rx + rw - rr - 1, ry + rh - 1);
        SDL_RenderDrawLine(ren_, rx, ry + rr, rx, ry + rh - rr - 1);
        SDL_RenderDrawLine(ren_, rx + rw - 1, ry + rr, rx + rw - 1, ry + rh - rr - 1);

        // Corner arcs
        for (int dy = 0; dy <= rr; ++dy) {
            float fy = static_cast<float>(rr - dy);
            int dx = static_cast<int>(std::sqrt(std::max(0.0f, static_cast<float>(rr * rr) - fy * fy)) + 0.5f);
            int lx = rx + rr - dx;
            int rrx = rx + rw - 1 - rr + dx;
            SDL_RenderDrawPoint(ren_, lx, ry + dy);
            SDL_RenderDrawPoint(ren_, rrx, ry + dy);
            SDL_RenderDrawPoint(ren_, lx, ry + rh - 1 - dy);
            SDL_RenderDrawPoint(ren_, rrx, ry + rh - 1 - dy);
        }
    }
}

void Renderer::fillGlassCard(int x, int y, int w, int h, int radius, Color fill, Color border,
                             bool focused, Color accent, int glowPad) {
    if (focused) {
        Color g1{accent.r, accent.g, accent.b, 52};
        Color g2{accent.r, accent.g, accent.b, 28};
        fillRoundedRect(x - glowPad, y - glowPad, w + 2 * glowPad, h + 2 * glowPad, radius + glowPad, g2);
        fillRoundedRect(x - glowPad / 2, y - glowPad / 2, w + glowPad, h + glowPad, radius + glowPad / 2, g1);
    }
    fillRoundedRect(x, y, w, h, radius, fill);
    if (focused) {
        strokeRoundedRect(x, y, w, h, radius, 3, accent);
    } else {
        strokeRoundedRect(x, y, w, h, radius, 1, border);
    }
}

void Renderer::fillGradientRoundedRect(int x, int y, int w, int h, int radius, Color top, Color bottom) {
    if (w <= 0 || h <= 0) return;
    int r = std::min(radius, std::min(w, h) / 2);
    for (int dy = 0; dy < h; ++dy) {
        float t = h > 1 ? static_cast<float>(dy) / static_cast<float>(h - 1) : 0.0f;
        uint8_t R = static_cast<uint8_t>(top.r + (bottom.r - top.r) * t);
        uint8_t G = static_cast<uint8_t>(top.g + (bottom.g - top.g) * t);
        uint8_t B = static_cast<uint8_t>(top.b + (bottom.b - top.b) * t);
        uint8_t A = static_cast<uint8_t>(top.a + (bottom.a - top.a) * t);

        int inset = 0;
        if (dy < r) {
            float fy = static_cast<float>(r - dy) - 0.5f;
            float dx = std::sqrt(std::max(0.0f, static_cast<float>(r * r) - fy * fy));
            inset = r - static_cast<int>(dx + 0.5f);
        } else if (dy >= h - r) {
            int by = h - 1 - dy;
            float fy = static_cast<float>(r - by) - 0.5f;
            float dx = std::sqrt(std::max(0.0f, static_cast<float>(r * r) - fy * fy));
            inset = r - static_cast<int>(dx + 0.5f);
        }
        int spanW = w - 2 * inset;
        if (spanW > 0) {
            SDL_SetRenderDrawColor(ren_, R, G, B, A);
            SDL_RenderDrawLine(ren_, x + inset, y + dy, x + inset + spanW - 1, y + dy);
        }
    }
}

void Renderer::fillCircle(int cx, int cy, int r, Color c) {
    if (r <= 0 || c.a == 0) return;
    SDL_SetRenderDrawColor(ren_, c.r, c.g, c.b, c.a);
    for (int dy = -r; dy <= r; ++dy) {
        int dx = static_cast<int>(std::sqrt(static_cast<float>(r * r - dy * dy)) + 0.5f);
        SDL_RenderDrawLine(ren_, cx - dx, cy + dy, cx + dx, cy + dy);
    }
}

void Renderer::strokeCircle(int cx, int cy, int r, int thickness, Color c) {
    if (r <= 0 || thickness <= 0 || c.a == 0) return;
    SDL_SetRenderDrawColor(ren_, c.r, c.g, c.b, c.a);
    int rOuter = r;
    int rInner = std::max(0, r - thickness);
    for (int dy = -rOuter; dy <= rOuter; ++dy) {
        for (int dx = -rOuter; dx <= rOuter; ++dx) {
            int d2 = dx * dx + dy * dy;
            if (d2 <= rOuter * rOuter && d2 >= rInner * rInner) {
                SDL_RenderDrawPoint(ren_, cx + dx, cy + dy);
            }
        }
    }
}

void Renderer::drawLine(int x1, int y1, int x2, int y2, Color c) {
    SDL_SetRenderDrawColor(ren_, c.r, c.g, c.b, c.a);
    SDL_RenderDrawLine(ren_, x1, y1, x2, y2);
}

void Renderer::drawText(const std::string& text, int x, int y, int sizePx, Color c,
                        FontKind kind, int alignX, int alignY, int maxWidth) {
    if (text.empty()) return;
    TTF_Font* font = getFont(kind, sizePx);
    if (!font) return;

    std::string display = text;
    if (maxWidth > 0) {
        int w = 0, h = 0;
        TTF_SizeUTF8(font, display.c_str(), &w, &h);
        if (w > maxWidth) {
            while (display.size() > 3) {
                display.pop_back();
                std::string probe = display + "...";
                TTF_SizeUTF8(font, probe.c_str(), &w, &h);
                if (w <= maxWidth) {
                    display = probe;
                    break;
                }
            }
        }
    }

    std::string key = std::to_string(static_cast<int>(kind)) + ":" + std::to_string(sizePx) + ":" +
                      std::to_string(c.r) + "," + std::to_string(c.g) + "," + std::to_string(c.b) + "," + std::to_string(c.a) +
                      ":" + display;

    CachedText* ct = nullptr;
    auto it = textCache_.find(key);
    if (it != textCache_.end()) {
        ct = &it->second;
        ct->lastUsedFrame = frame_;
    } else {
        SDL_Color sc{c.r, c.g, c.b, c.a};
        SDL_Surface* surf = TTF_RenderUTF8_Blended(font, display.c_str(), sc);
        if (!surf) return;
        SDL_Texture* tex = SDL_CreateTextureFromSurface(ren_, surf);
        int tw = surf->w;
        int th = surf->h;
        SDL_FreeSurface(surf);
        if (!tex) return;
        CachedText entry{tex, tw, th, frame_};
        auto [insIt, ok] = textCache_.emplace(key, entry);
        ct = &insIt->second;
    }

    int drawX = x;
    int drawY = y;
    if (alignX == 1) drawX -= ct->w / 2;
    else if (alignX == 2) drawX -= ct->w;
    if (alignY == 1) drawY -= ct->h / 2;
    else if (alignY == 2) drawY -= ct->h;

    SDL_Rect dst{drawX, drawY, ct->w, ct->h};
    SDL_RenderCopy(ren_, ct->tex, nullptr, &dst);
}

int Renderer::measureTextWidth(const std::string& text, int sizePx, FontKind kind) {
    if (text.empty()) return 0;
    TTF_Font* font = getFont(kind, sizePx);
    if (!font) return 0;
    int w = 0, h = 0;
    TTF_SizeUTF8(font, text.c_str(), &w, &h);
    return w;
}

int Renderer::lineHeight(int sizePx, FontKind kind) {
    TTF_Font* font = getFont(kind, sizePx);
    return font ? TTF_FontLineSkip(font) : sizePx;
}

void Renderer::pushClip(int x, int y, int w, int h) {
    SDL_Rect r{x, y, std::max(0, w), std::max(0, h)};
    SDL_RenderSetClipRect(ren_, &r);
}

void Renderer::popClip() {
    SDL_RenderSetClipRect(ren_, nullptr);
}

void Renderer::drawIconStorage(int cx, int cy, int size, Color c) {
    int w = size;
    int h = static_cast<int>(size * 0.78f);
    strokeRoundedRect(cx - w / 2, cy - h / 2, w, h, 5, 2, c);
    drawLine(cx - w / 2 + 4, cy + 2, cx + w / 2 - 4, cy + 2, c);
    fillCircle(cx + w / 4, cy + h / 4 - 1, 2, c);
}

void Renderer::drawIconWifi(int cx, int cy, int size, Color c, int bars) {
    int baseY = cy + size / 3;
    fillCircle(cx, baseY, std::max(2, size / 10), c);
    for (int ring = 1; ring <= 3; ++ring) {
        if (ring > bars) break;
        int r = (size * ring) / 5;
        SDL_SetRenderDrawColor(ren_, c.r, c.g, c.b, c.a);
        for (int deg = -135; deg <= -45; deg += 2) {
            float rad = static_cast<float>(deg) * 3.14159265f / 180.0f;
            int px = cx + static_cast<int>(std::cos(rad) * r);
            int py = baseY + static_cast<int>(std::sin(rad) * r);
            SDL_RenderDrawPoint(ren_, px, py);
            SDL_RenderDrawPoint(ren_, px, py + 1);
        }
    }
}

void Renderer::drawIconSettings(int cx, int cy, int size, Color c) {
    int rOuter = size / 2 - 2;
    int rInner = size / 5;
    strokeCircle(cx, cy, rOuter - 3, 2, c);
    strokeCircle(cx, cy, rInner, 2, c);
    for (int i = 0; i < 8; ++i) {
        float ang = static_cast<float>(i) * 3.14159265f / 4.0f;
        int x1 = cx + static_cast<int>(std::cos(ang) * (rOuter - 3));
        int y1 = cy + static_cast<int>(std::sin(ang) * (rOuter - 3));
        int x2 = cx + static_cast<int>(std::cos(ang) * (rOuter + 2));
        int y2 = cy + static_cast<int>(std::sin(ang) * (rOuter + 2));
        drawLine(x1, y1, x2, y2, c);
    }
}

void Renderer::drawIconYouTube(int cx, int cy, int size) {
    int bw = size;
    int bh = static_cast<int>(size * 0.70f);
    fillRoundedRect(cx - bw / 2, cy - bh / 2, bw, bh, bh / 4, {235, 16, 16, 255});
    int triH = bh / 2;
    int x0 = cx - triH / 3;
    for (int dy = -triH / 2; dy <= triH / 2; ++dy) {
        float frac = 1.0f - std::abs(static_cast<float>(dy)) / static_cast<float>(triH / 2 + 0.1f);
        int len = static_cast<int>(triH * 0.85f * frac);
        if (len > 0) {
            drawLine(x0, cy + dy, x0 + len, cy + dy, {255, 255, 255, 255});
        }
    }
}

void Renderer::drawIconStore(int cx, int cy, int size, Color c) {
    int w = static_cast<int>(size * 0.82f);
    int h = static_cast<int>(size * 0.65f);
    strokeRoundedRect(cx - w / 2, cy - h / 3, w, h, 5, 2, c);
    int r = w / 4;
    for (int deg = 180; deg <= 360; deg += 4) {
        float rad = static_cast<float>(deg) * 3.14159265f / 180.0f;
        int px = cx + static_cast<int>(std::cos(rad) * r);
        int py = cy - h / 3 + static_cast<int>(std::sin(rad) * r);
        SDL_SetRenderDrawColor(ren_, c.r, c.g, c.b, c.a);
        SDL_RenderDrawPoint(ren_, px, py);
        SDL_RenderDrawPoint(ren_, px, py - 1);
    }
}

void Renderer::drawIconTerminal(int cx, int cy, int size, Color c) {
    strokeRoundedRect(cx - size / 2, cy - size * 2 / 5, size, size * 4 / 5, 6, 2, c);
    drawText(">_", cx, cy, std::max(14, size / 2), {76, 255, 154, 255}, FontKind::Mono, 1, 1);
}

void Renderer::drawIconBrowser(int cx, int cy, int size, Color c) {
    int r = size / 2 - 2;
    strokeCircle(cx, cy, r, 2, c);
    drawLine(cx - r, cy, cx + r, cy, c);
    drawLine(cx, cy - r, cx, cy + r, c);
}

void Renderer::drawIconFiles(int cx, int cy, int size, Color c) {
    int w = size;
    int h = static_cast<int>(size * 0.72f);
    fillRoundedRect(cx - w / 2, cy - h / 2 - 3, w / 2, 8, 3, c);
    strokeRoundedRect(cx - w / 2, cy - h / 2, w, h, 5, 2, c);
}

void Renderer::drawIconMusic(int cx, int cy, int size, Color c) {
    int r = std::max(3, size / 6);
    fillCircle(cx - size / 5, cy + size / 4, r, c);
    fillCircle(cx + size / 5, cy + size / 5, r, c);
    fillRect(cx - size / 5 + r - 2, cy - size / 3, 3, size * 7 / 12, c);
    fillRect(cx + size / 5 + r - 2, cy - size / 3 - 2, 3, size * 7 / 12, c);
    fillRect(cx - size / 5 + r - 2, cy - size / 3 - 2, size * 2 / 5 + 3, 4, c);
}

void Renderer::drawIconPower(int cx, int cy, int size, Color c) {
    int r = size / 2 - 3;
    strokeCircle(cx, cy + 1, r, 2, c);
    fillRect(cx - 2, cy - r - 2, 4, r, c);
}

} // namespace tvos
