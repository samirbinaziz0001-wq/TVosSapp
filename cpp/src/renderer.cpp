#include "renderer.hpp"
#include "default_wallpaper.hpp"
#include "embedded_fonts.hpp"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_FAILURE_STRINGS
#include "stb_image.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <vector>

namespace fs = std::filesystem;

namespace tvos {

namespace {

constexpr float PI = 3.14159265358979f;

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

Color sampleStops(const std::vector<GradientStop>& stops, float t) {
    if (stops.empty()) return {255, 255, 255, 255};
    if (t <= stops.front().pos) return stops.front().col;
    if (t >= stops.back().pos) return stops.back().col;
    for (size_t i = 0; i + 1 < stops.size(); ++i) {
        const auto& a = stops[i];
        const auto& b = stops[i + 1];
        if (t >= a.pos && t <= b.pos) {
            float span = std::max(0.0001f, b.pos - a.pos);
            float f = (t - a.pos) / span;
            return {
                static_cast<uint8_t>(a.col.r + (b.col.r - a.col.r) * f),
                static_cast<uint8_t>(a.col.g + (b.col.g - a.col.g) * f),
                static_cast<uint8_t>(a.col.b + (b.col.b - a.col.b) * f),
                static_cast<uint8_t>(a.col.a + (b.col.a - a.col.a) * f)
            };
        }
    }
    return stops.back().col;
}

float sdRoundedBox(float px, float py, float halfW, float halfH, float r) {
    float qx = std::abs(px) - (halfW - r);
    float qy = std::abs(py) - (halfH - r);
    float outD = std::hypot(std::max(qx, 0.0f), std::max(qy, 0.0f));
    float inD = std::min(std::max(qx, qy), 0.0f);
    return outD + inD - r;
}

std::string colKey(Color c) {
    return std::to_string(c.r) + "," + std::to_string(c.g) + "," + std::to_string(c.b) + "," + std::to_string(c.a);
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

    uiRegularPath_ = findSystemFontPath(FontKind::UiRegular);
    uiBoldPath_ = findSystemFontPath(FontKind::UiSemiBold);
    monoPath_ = findSystemFontPath(FontKind::Mono);
}

Renderer::~Renderer() {
    if (wpTexture_) SDL_DestroyTexture(wpTexture_);
    for (auto& kv : texCache_) {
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

    if (texCache_.size() > 750) {
        for (auto it = texCache_.begin(); it != texCache_.end();) {
            if (frame_ - it->second.lastUsedFrame > 360) {
                if (it->second.tex) SDL_DestroyTexture(it->second.tex);
                it = texCache_.erase(it);
            } else {
                ++it;
            }
        }
    }
}

void Renderer::endFrame() {
    SDL_RenderPresent(ren_);
}

std::string Renderer::findSystemFontPath(FontKind kind) const {
#ifdef _WIN32
    if (kind == FontKind::UiSemiBold) {
        return firstExistingFile({
            "C:\\Windows\\Fonts\\seguisb.ttf",
            "C:\\Windows\\Fonts\\segoeuib.ttf",
            "C:\\Windows\\Fonts\\arialbd.ttf"
        });
    }
    if (kind == FontKind::Mono) {
        return firstExistingFile({
            "C:\\Windows\\Fonts\\consola.ttf",
            "C:\\Windows\\Fonts\\lucon.ttf"
        });
    }
    return firstExistingFile({
        "C:\\Windows\\Fonts\\segoeui.ttf",
        "C:\\Windows\\Fonts\\arial.ttf"
    });
#else
    if (kind == FontKind::UiSemiBold) {
        return firstExistingFile({
            "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
            "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf",
            "/usr/share/fonts/truetype/noto/NotoSans-Bold.ttf"
        });
    }
    if (kind == FontKind::Mono) {
        return firstExistingFile({
            "/usr/share/fonts/truetype/jetbrains-mono/JetBrainsMono-Regular.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
            "/usr/share/fonts/truetype/liberation/LiberationMono-Regular.ttf"
        });
    }
    return firstExistingFile({
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
        "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf"
    });
#endif
}

TTF_Font* Renderer::getFont(FontKind kind, int sizePx) {
    int pt = std::clamp(sizePx, 8, 220);
    uint64_t key = (static_cast<uint64_t>(kind) << 16) | static_cast<uint64_t>(pt);
    auto it = fonts_.find(key);
    if (it != fonts_.end()) return it->second;

    TTF_Font* f = nullptr;
    auto openMem = [&](const unsigned char* data, std::size_t len) -> TTF_Font* {
        SDL_RWops* rw = SDL_RWFromConstMem(data, static_cast<int>(len));
        return rw ? TTF_OpenFontRW(rw, 1, pt) : nullptr;
    };

    switch (kind) {
        case FontKind::OutfitLight:    f = openMem(FONT_OUTFIT_LIGHT, FONT_OUTFIT_LIGHT_LEN); break;
        case FontKind::OutfitRegular:  f = openMem(FONT_OUTFIT_REGULAR, FONT_OUTFIT_REGULAR_LEN); break;
        case FontKind::OutfitMedium:   f = openMem(FONT_OUTFIT_MEDIUM, FONT_OUTFIT_MEDIUM_LEN); break;
        case FontKind::OutfitSemiBold: f = openMem(FONT_OUTFIT_SEMIBOLD, FONT_OUTFIT_SEMIBOLD_LEN); break;
        case FontKind::BebasNeue:      f = openMem(FONT_BEBAS_NEUE, FONT_BEBAS_NEUE_LEN); break;
        case FontKind::UiSemiBold:
            if (!uiBoldPath_.empty()) f = TTF_OpenFont(uiBoldPath_.c_str(), pt);
            if (!f) f = openMem(FONT_OUTFIT_SEMIBOLD, FONT_OUTFIT_SEMIBOLD_LEN);
            break;
        case FontKind::Mono:
            if (!monoPath_.empty()) f = TTF_OpenFont(monoPath_.c_str(), pt);
            break;
        case FontKind::UiRegular:
        default:
            if (!uiRegularPath_.empty()) f = TTF_OpenFont(uiRegularPath_.c_str(), pt);
            if (!f) f = openMem(FONT_OUTFIT_REGULAR, FONT_OUTFIT_REGULAR_LEN);
            break;
    }

    if (!f) {
        f = openMem(FONT_OUTFIT_REGULAR, FONT_OUTFIT_REGULAR_LEN);
    }
    fonts_[key] = f;
    return f;
}

bool Renderer::setEmbeddedOriginalWallpaper() {
    const std::string key = "embedded:original_tvos";
    if (currentWpKey_ == key && wpTexture_) return true;

    int tw = 0, th = 0, comp = 0;
    stbi_uc* rgba = stbi_load_from_memory(
        DEFAULT_WP_JPG, static_cast<int>(DEFAULT_WP_JPG_LEN), &tw, &th, &comp, 4);
    if (!rgba || tw <= 0 || th <= 0) return false;

    SDL_Texture* tex = SDL_CreateTexture(ren_, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, tw, th);
    if (!tex) {
        stbi_image_free(rgba);
        return false;
    }
    SDL_UpdateTexture(tex, nullptr, rgba, tw * 4);
    SDL_SetTextureScaleMode(tex, SDL_ScaleModeLinear);
    stbi_image_free(rgba);

    if (wpTexture_) SDL_DestroyTexture(wpTexture_);
    wpTexture_ = tex;
    wpTexW_ = tw;
    wpTexH_ = th;
    currentWpKey_ = key;
    return true;
}

bool Renderer::setImageWallpaper(const std::string& path) {
    const std::string key = "img:" + path;
    if (currentWpKey_ == key && wpTexture_) return true;

    int tw = 0, th = 0, comp = 0;
    stbi_uc* rgba = stbi_load(path.c_str(), &tw, &th, &comp, 4);
    if (!rgba || tw <= 0 || th <= 0) return false;

    SDL_Texture* tex = SDL_CreateTexture(ren_, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, tw, th);
    if (!tex) {
        stbi_image_free(rgba);
        return false;
    }
    SDL_UpdateTexture(tex, nullptr, rgba, tw * 4);
    SDL_SetTextureScaleMode(tex, SDL_ScaleModeLinear);
    stbi_image_free(rgba);

    if (wpTexture_) SDL_DestroyTexture(wpTexture_);
    wpTexture_ = tex;
    wpTexW_ = tw;
    wpTexH_ = th;
    currentWpKey_ = key;
    return true;
}

void Renderer::setProceduralWallpaper(const WallpaperEntry& wp) {
    const std::string key = "proc:" + wp.id;
    if (currentWpKey_ == key && wpTexture_) return;

    const int tw = 480;
    const int th = 270;
    std::vector<uint32_t> pixels(static_cast<size_t>(tw) * th);
    for (int y = 0; y < th; ++y) {
        float ny = static_cast<float>(y) / static_cast<float>(th - 1);
        for (int x = 0; x < tw; ++x) {
            float nx = static_cast<float>(x) / static_cast<float>(tw - 1);
            float r = wp.c1.r * (1.0f - 0.3f * ny) + 6.0f;
            float g = wp.c1.g * (1.0f - 0.3f * ny) + 8.0f;
            float b = wp.c1.b * (1.0f - 0.2f * ny) + 12.0f;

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

            uint8_t R = static_cast<uint8_t>(clampByte(r));
            uint8_t G = static_cast<uint8_t>(clampByte(g));
            uint8_t B = static_cast<uint8_t>(clampByte(b));
            pixels[static_cast<size_t>(y) * tw + x] =
                (255u << 24) | (static_cast<uint32_t>(R) << 16) |
                (static_cast<uint32_t>(G) << 8) | static_cast<uint32_t>(B);
        }
    }

    SDL_Texture* tex = SDL_CreateTexture(ren_, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, tw, th);
    if (tex) {
        SDL_UpdateTexture(tex, nullptr, pixels.data(), tw * 4);
        SDL_SetTextureScaleMode(tex, SDL_ScaleModeLinear);
        if (wpTexture_) SDL_DestroyTexture(wpTexture_);
        wpTexture_ = tex;
        wpTexW_ = tw;
        wpTexH_ = th;
        currentWpKey_ = key;
    }
}

void Renderer::renderWallpaper(bool settingsBackdrop, float brightness01, bool nightLight, int warmth0100) {
    if (wpTexture_ && wpTexW_ > 0 && wpTexH_ > 0) {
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

    if (settingsBackdrop) {
        // Exact #bg:after gradient: rgba(4,6,14,.50) -> rgba(4,6,14,.68)
        int bands = 32;
        for (int i = 0; i < bands; ++i) {
            float t = static_cast<float>(i) / static_cast<float>(bands - 1);
            uint8_t a = static_cast<uint8_t>(128.0f + t * (173.0f - 128.0f));
            int y0 = (h_ * i) / bands;
            int y1 = (h_ * (i + 1)) / bands;
            fillRect(0, y0, w_, std::max(1, y1 - y0), {4, 6, 14, a});
        }
    } else {
        // Exact .hv dual gradient:
        // 1) linear-gradient(to top, rgba(0,0,0,.6), transparent 38%)
        int botH = static_cast<int>(h_ * 0.38f);
        int bands = 32;
        for (int i = 0; i < bands; ++i) {
            float t = static_cast<float>(i) / static_cast<float>(bands - 1);
            uint8_t a = static_cast<uint8_t>(t * 153.0f);
            int y0 = h_ - botH + (botH * i) / bands;
            int y1 = h_ - botH + (botH * (i + 1)) / bands;
            fillRect(0, y0, w_, std::max(1, y1 - y0), {0, 0, 0, a});
        }
        // 2) linear-gradient(to right, rgba(0,0,0,.3), transparent 30%)
        int leftW = static_cast<int>(w_ * 0.30f);
        for (int i = 0; i < bands; ++i) {
            float t = 1.0f - static_cast<float>(i) / static_cast<float>(bands - 1);
            uint8_t a = static_cast<uint8_t>(t * 77.0f);
            int x0 = (leftW * i) / bands;
            int x1 = (leftW * (i + 1)) / bands;
            fillRect(x0, 0, std::max(1, x1 - x0), h_, {0, 0, 0, a});
        }
    }

    // Exact #warm: #ff9a2e multiply blend, opacity warmth/100 * 0.4
    if (nightLight && warmth0100 > 0) {
        float p = std::clamp(warmth0100, 0, 100) / 100.0f * 0.4f;
        uint8_t modR = 255;
        uint8_t modG = static_cast<uint8_t>(255.0f * (1.0f - p) + 154.0f * p);
        uint8_t modB = static_cast<uint8_t>(255.0f * (1.0f - p) + 46.0f * p);
        SDL_SetRenderDrawBlendMode(ren_, SDL_BLENDMODE_MOD);
        SDL_SetRenderDrawColor(ren_, modR, modG, modB, 255);
        SDL_Rect full{0, 0, w_, h_};
        SDL_RenderFillRect(ren_, &full);
        SDL_SetRenderDrawBlendMode(ren_, SDL_BLENDMODE_BLEND);
    }

    // Exact #dim: (100 - bri) * 0.007 black opacity
    float dimOpacity = std::clamp((1.0f - brightness01) * 0.7f, 0.0f, 0.72f);
    if (dimOpacity > 0.005f) {
        fillRect(0, 0, w_, h_, {0, 0, 0, static_cast<uint8_t>(dimOpacity * 255.0f)});
    }
}

SDL_Texture* Renderer::getOrBuildTexture(const std::string& key, int w, int h,
                                         const std::function<void(std::vector<uint32_t>&)>& painter) {
    if (w <= 0 || h <= 0) return nullptr;
    auto it = texCache_.find(key);
    if (it != texCache_.end()) {
        it->second.lastUsedFrame = frame_;
        return it->second.tex;
    }

    std::vector<uint32_t> pixels(static_cast<size_t>(w) * h, 0);
    painter(pixels);

    SDL_Texture* tex = SDL_CreateTexture(ren_, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, w, h);
    if (!tex) return nullptr;
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
    SDL_UpdateTexture(tex, nullptr, pixels.data(), w * 4);
    texCache_.emplace(key, CachedTex{tex, w, h, frame_});
    return tex;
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
    std::string key = "frr:" + std::to_string(w) + "x" + std::to_string(h) + ":" + std::to_string(r) + ":" + colKey(c);
    SDL_Texture* tex = getOrBuildTexture(key, w, h, [&](std::vector<uint32_t>& px) {
        float hw = w * 0.5f;
        float hh = h * 0.5f;
        float rr = static_cast<float>(r);
        for (int py = 0; py < h; ++py) {
            float cy = (py + 0.5f) - hh;
            for (int pxX = 0; pxX < w; ++pxX) {
                float cx = (pxX + 0.5f) - hw;
                float d = sdRoundedBox(cx, cy, hw, hh, rr);
                if (d < 0.7f) {
                    float aa = std::clamp(0.7f - d, 0.0f, 1.0f);
                    uint8_t a = static_cast<uint8_t>(c.a * aa);
                    px[static_cast<size_t>(py) * w + pxX] =
                        (static_cast<uint32_t>(a) << 24) | (static_cast<uint32_t>(c.r) << 16) |
                        (static_cast<uint32_t>(c.g) << 8) | static_cast<uint32_t>(c.b);
                }
            }
        }
    });
    if (tex) {
        SDL_Rect dst{x, y, w, h};
        SDL_RenderCopy(ren_, tex, nullptr, &dst);
    }
}

void Renderer::strokeRoundedRect(int x, int y, int w, int h, int radius, int thickness, Color c) {
    if (w <= 0 || h <= 0 || thickness <= 0 || c.a == 0) return;
    int r = std::min(radius, std::min(w, h) / 2);
    std::string key = "srr:" + std::to_string(w) + "x" + std::to_string(h) + ":" + std::to_string(r) + ":" + std::to_string(thickness) + ":" + colKey(c);
    SDL_Texture* tex = getOrBuildTexture(key, w, h, [&](std::vector<uint32_t>& px) {
        float hw = w * 0.5f;
        float hh = h * 0.5f;
        float rr = static_cast<float>(r);
        float th = static_cast<float>(thickness);
        for (int py = 0; py < h; ++py) {
            float cy = (py + 0.5f) - hh;
            for (int pxX = 0; pxX < w; ++pxX) {
                float cx = (pxX + 0.5f) - hw;
                float d = sdRoundedBox(cx, cy, hw, hh, rr);
                if (d <= 0.6f && d >= -th - 0.6f) {
                    float aOut = std::clamp(0.6f - d, 0.0f, 1.0f);
                    float aIn = std::clamp(d + th + 0.6f, 0.0f, 1.0f);
                    uint8_t a = static_cast<uint8_t>(c.a * std::min(aOut, aIn));
                    px[static_cast<size_t>(py) * w + pxX] =
                        (static_cast<uint32_t>(a) << 24) | (static_cast<uint32_t>(c.r) << 16) |
                        (static_cast<uint32_t>(c.g) << 8) | static_cast<uint32_t>(c.b);
                }
            }
        }
    });
    if (tex) {
        SDL_Rect dst{x, y, w, h};
        SDL_RenderCopy(ren_, tex, nullptr, &dst);
    }
}

void Renderer::fillGlassCard(int x, int y, int w, int h, int radius, Color fill, Color border,
                             bool focused, Color accent, int borderPx, int focusBorderPx) {
    if (focused) {
        fillRoundedRect(x - 6, y - 6, w + 12, h + 12, radius + 5, {accent.r, accent.g, accent.b, 30});
        fillRoundedRect(x - 3, y - 3, w + 6, h + 6, radius + 3, {accent.r, accent.g, accent.b, 55});
    }
    fillRoundedRect(x, y, w, h, radius, fill);
    if (focused) {
        strokeRoundedRect(x, y, w, h, radius, std::max(2, focusBorderPx), accent);
    } else if (border.a > 0 && borderPx > 0) {
        strokeRoundedRect(x, y, w, h, radius, borderPx, border);
    }
}

void Renderer::fillGradientRoundedRect(int x, int y, int w, int h, int radius,
                                       const std::vector<GradientStop>& stops, float angleDeg) {
    if (w <= 0 || h <= 0 || stops.empty()) return;
    int r = std::min(radius, std::min(w, h) / 2);
    std::string key = "grr:" + std::to_string(w) + "x" + std::to_string(h) + ":" + std::to_string(r) + ":" +
                      std::to_string(static_cast<int>(angleDeg));
    for (const auto& s : stops) {
        key += "|" + std::to_string(static_cast<int>(s.pos * 100)) + ":" + colKey(s.col);
    }

    SDL_Texture* tex = getOrBuildTexture(key, w, h, [&](std::vector<uint32_t>& px) {
        float rad = angleDeg * PI / 180.0f;
        float dx = std::sin(rad);
        float dy = -std::cos(rad);
        float denom = std::abs(dx) + std::abs(dy);
        if (denom < 0.001f) denom = 1.0f;

        float hw = w * 0.5f;
        float hh = h * 0.5f;
        float rr = static_cast<float>(r);

        for (int py = 0; py < h; ++py) {
            float cy = (py + 0.5f) - hh;
            float ny = (py + 0.5f) / h - 0.5f;
            for (int pxX = 0; pxX < w; ++pxX) {
                float cx = (pxX + 0.5f) - hw;
                float d = sdRoundedBox(cx, cy, hw, hh, rr);
                if (d < 0.7f) {
                    float nx = (pxX + 0.5f) / w - 0.5f;
                    float t = std::clamp((nx * dx + ny * dy) / denom + 0.5f, 0.0f, 1.0f);
                    Color c = sampleStops(stops, t);
                    float aa = std::clamp(0.7f - d, 0.0f, 1.0f);
                    uint8_t a = static_cast<uint8_t>(c.a * aa);
                    px[static_cast<size_t>(py) * w + pxX] =
                        (static_cast<uint32_t>(a) << 24) | (static_cast<uint32_t>(c.r) << 16) |
                        (static_cast<uint32_t>(c.g) << 8) | static_cast<uint32_t>(c.b);
                }
            }
        }
    });

    if (tex) {
        SDL_Rect dst{x, y, w, h};
        SDL_RenderCopy(ren_, tex, nullptr, &dst);
    }
}

void Renderer::fillCircle(int cx, int cy, int r, Color c) {
    if (r <= 0 || c.a == 0) return;
    int d = r * 2 + 2;
    std::string key = "fc:" + std::to_string(r) + ":" + colKey(c);
    SDL_Texture* tex = getOrBuildTexture(key, d, d, [&](std::vector<uint32_t>& px) {
        float mid = d * 0.5f;
        for (int py = 0; py < d; ++py) {
            for (int pxX = 0; pxX < d; ++pxX) {
                float dist = std::hypot(pxX + 0.5f - mid, py + 0.5f - mid);
                if (dist <= r + 0.6f) {
                    float aa = std::clamp(r + 0.6f - dist, 0.0f, 1.0f);
                    uint8_t a = static_cast<uint8_t>(c.a * aa);
                    px[static_cast<size_t>(py) * d + pxX] =
                        (static_cast<uint32_t>(a) << 24) | (static_cast<uint32_t>(c.r) << 16) |
                        (static_cast<uint32_t>(c.g) << 8) | static_cast<uint32_t>(c.b);
                }
            }
        }
    });
    if (tex) {
        SDL_Rect dst{cx - d / 2, cy - d / 2, d, d};
        SDL_RenderCopy(ren_, tex, nullptr, &dst);
    }
}

void Renderer::strokeCircle(int cx, int cy, int r, int thickness, Color c) {
    if (r <= 0 || thickness <= 0 || c.a == 0) return;
    int d = r * 2 + 4;
    std::string key = "sc:" + std::to_string(r) + ":" + std::to_string(thickness) + ":" + colKey(c);
    SDL_Texture* tex = getOrBuildTexture(key, d, d, [&](std::vector<uint32_t>& px) {
        float mid = d * 0.5f;
        float rOut = static_cast<float>(r);
        float rIn = std::max(0.0f, rOut - static_cast<float>(thickness));
        for (int py = 0; py < d; ++py) {
            for (int pxX = 0; pxX < d; ++pxX) {
                float dist = std::hypot(pxX + 0.5f - mid, py + 0.5f - mid);
                if (dist <= rOut + 0.6f && dist >= rIn - 0.6f) {
                    float aOut = std::clamp(rOut + 0.6f - dist, 0.0f, 1.0f);
                    float aIn = std::clamp(dist - rIn + 0.6f, 0.0f, 1.0f);
                    uint8_t a = static_cast<uint8_t>(c.a * std::min(aOut, aIn));
                    px[static_cast<size_t>(py) * d + pxX] =
                        (static_cast<uint32_t>(a) << 24) | (static_cast<uint32_t>(c.r) << 16) |
                        (static_cast<uint32_t>(c.g) << 8) | static_cast<uint32_t>(c.b);
                }
            }
        }
    });
    if (tex) {
        SDL_Rect dst{cx - d / 2, cy - d / 2, d, d};
        SDL_RenderCopy(ren_, tex, nullptr, &dst);
    }
}

void Renderer::drawLine(int x1, int y1, int x2, int y2, Color c) {
    SDL_SetRenderDrawColor(ren_, c.r, c.g, c.b, c.a);
    SDL_RenderDrawLine(ren_, x1, y1, x2, y2);
}

void Renderer::drawThickLine(float x1, float y1, float x2, float y2, float thickness, Color c) {
    SDL_SetRenderDrawColor(ren_, c.r, c.g, c.b, c.a);
    float dx = x2 - x1;
    float dy = y2 - y1;
    float len = std::hypot(dx, dy);
    if (len < 0.001f) {
        fillCircle(static_cast<int>(x1), static_cast<int>(y1), std::max(1, static_cast<int>(thickness * 0.5f)), c);
        return;
    }
    int steps = std::max(2, static_cast<int>(len * 1.5f));
    int rad = std::max(1, static_cast<int>(std::round(thickness * 0.5f)));
    for (int i = 0; i <= steps; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(steps);
        int px = static_cast<int>(std::round(x1 + dx * t));
        int py = static_cast<int>(std::round(y1 + dy * t));
        if (rad <= 1) SDL_RenderDrawPoint(ren_, px, py);
        else {
            SDL_Rect r{px - rad + 1, py - rad + 1, rad * 2 - 1, rad * 2 - 1};
            SDL_RenderFillRect(ren_, &r);
        }
    }
}

void Renderer::drawConicRing(int cx, int cy, int outerR, int innerR, float angleDeg, Color accent) {
    int d = outerR * 2 + 4;
    // Build unrotated conic texture once per (outerR, innerR, accent), rotate via SDL_RenderCopyEx!
    std::string key = "conic:" + std::to_string(outerR) + ":" + std::to_string(innerR) + ":" + colKey(accent);
    SDL_Texture* tex = getOrBuildTexture(key, d, d, [&](std::vector<uint32_t>& px) {
        std::vector<GradientStop> stops = {
            {0.00f, accent},
            {0.33f, {53, 224, 192, 255}},
            {0.66f, {177, 60, 255, 255}},
            {1.00f, accent}
        };
        float mid = d * 0.5f;
        for (int py = 0; py < d; ++py) {
            for (int pxX = 0; pxX < d; ++pxX) {
                float dx = pxX + 0.5f - mid;
                float dy = py + 0.5f - mid;
                float dist = std::hypot(dx, dy);
                if (dist <= outerR + 0.6f && dist >= innerR - 0.6f) {
                    float aOut = std::clamp(outerR + 0.6f - dist, 0.0f, 1.0f);
                    float aIn = (innerR <= 0) ? 1.0f : std::clamp(dist - innerR + 0.6f, 0.0f, 1.0f);
                    float deg = std::fmod(std::atan2(dy, dx) * 180.0f / PI + 360.0f + 200.0f, 360.0f);
                    Color c = sampleStops(stops, deg / 360.0f);
                    uint8_t a = static_cast<uint8_t>(255.0f * std::min(aOut, aIn));
                    px[static_cast<size_t>(py) * d + pxX] =
                        (static_cast<uint32_t>(a) << 24) | (static_cast<uint32_t>(c.r) << 16) |
                        (static_cast<uint32_t>(c.g) << 8) | static_cast<uint32_t>(c.b);
                }
            }
        }
    });
    if (tex) {
        SDL_Rect dst{cx - d / 2, cy - d / 2, d, d};
        SDL_RenderCopyEx(ren_, tex, nullptr, &dst, static_cast<double>(angleDeg), nullptr, SDL_FLIP_NONE);
    }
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

    std::string key = "txt:" + std::to_string(static_cast<int>(kind)) + ":" + std::to_string(sizePx) + ":" +
                      colKey(c) + ":" + display;
    auto it = texCache_.find(key);
    CachedTex* ct = nullptr;
    if (it != texCache_.end()) {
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
        auto [ins, ok] = texCache_.emplace(key, CachedTex{tex, tw, th, frame_});
        ct = &ins->second;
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

void Renderer::drawSpacedText(const std::string& text, int x, int y, int sizePx, Color c,
                              FontKind kind, float letterSpacingPx, int alignX, int alignY) {
    if (text.empty()) return;
    TTF_Font* font = getFont(kind, sizePx);
    if (!font) return;

    int totalW = measureSpacedTextWidth(text, sizePx, kind, letterSpacingPx);
    int h = TTF_FontHeight(font);
    int curX = x;
    if (alignX == 1) curX -= totalW / 2;
    else if (alignX == 2) curX -= totalW;
    int drawY = y;
    if (alignY == 1) drawY -= h / 2;
    else if (alignY == 2) drawY -= h;

    for (size_t i = 0; i < text.size();) {
        unsigned char uc = static_cast<unsigned char>(text[i]);
        size_t len = 1;
        if ((uc & 0xE0) == 0xC0) len = 2;
        else if ((uc & 0xF0) == 0xE0) len = 3;
        else if ((uc & 0xF8) == 0xF0) len = 4;
        if (i + len > text.size()) len = text.size() - i;

        std::string glyph = text.substr(i, len);
        int gw = 0, gh = 0;
        TTF_SizeUTF8(font, glyph.c_str(), &gw, &gh);
        drawText(glyph, curX, drawY, sizePx, c, kind, 0, 0);
        curX += gw + static_cast<int>(std::round(letterSpacingPx));
        i += len;
    }
}

void Renderer::drawRainbowText(const std::string& text, int x, int y, int sizePx, FontKind kind,
                               int alignX, int alignY) {
    if (text.empty()) return;
    TTF_Font* font = getFont(kind, sizePx);
    if (!font) return;

    std::string key = "rtxt:" + std::to_string(static_cast<int>(kind)) + ":" + std::to_string(sizePx) + ":" + text;
    auto it = texCache_.find(key);
    CachedTex* ct = nullptr;
    if (it != texCache_.end()) {
        ct = &it->second;
        ct->lastUsedFrame = frame_;
    } else {
        SDL_Color white{255, 255, 255, 255};
        SDL_Surface* raw = TTF_RenderUTF8_Blended(font, text.c_str(), white);
        if (!raw) return;
        SDL_Surface* surf = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_ARGB8888, 0);
        SDL_FreeSurface(raw);
        if (!surf) return;

        // linear-gradient(90deg, #ff5a5f, #ffbd2e, #4cd964, #3aa0ff, #b05bff)
        std::vector<GradientStop> rainbow = {
            {0.00f, {255, 90, 95, 255}},
            {0.25f, {255, 189, 46, 255}},
            {0.50f, {76, 217, 100, 255}},
            {0.75f, {58, 160, 255, 255}},
            {1.00f, {176, 91, 255, 255}}
        };
        SDL_LockSurface(surf);
        for (int py = 0; py < surf->h; ++py) {
            auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(surf->pixels) + py * surf->pitch);
            for (int px = 0; px < surf->w; ++px) {
                uint8_t a = static_cast<uint8_t>((row[px] >> 24) & 0xFF);
                if (a == 0) continue;
                float t = surf->w > 1 ? static_cast<float>(px) / static_cast<float>(surf->w - 1) : 0.0f;
                Color c = sampleStops(rainbow, t);
                row[px] = (static_cast<uint32_t>(a) << 24) | (static_cast<uint32_t>(c.r) << 16) |
                          (static_cast<uint32_t>(c.g) << 8) | static_cast<uint32_t>(c.b);
            }
        }
        SDL_UnlockSurface(surf);

        SDL_Texture* tex = SDL_CreateTextureFromSurface(ren_, surf);
        int tw = surf->w;
        int th = surf->h;
        SDL_FreeSurface(surf);
        if (!tex) return;
        auto [ins, ok] = texCache_.emplace(key, CachedTex{tex, tw, th, frame_});
        ct = &ins->second;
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

int Renderer::measureSpacedTextWidth(const std::string& text, int sizePx, FontKind kind, float letterSpacingPx) {
    if (text.empty()) return 0;
    TTF_Font* font = getFont(kind, sizePx);
    if (!font) return 0;
    int total = 0;
    int count = 0;
    for (size_t i = 0; i < text.size();) {
        unsigned char uc = static_cast<unsigned char>(text[i]);
        size_t len = 1;
        if ((uc & 0xE0) == 0xC0) len = 2;
        else if ((uc & 0xF0) == 0xE0) len = 3;
        else if ((uc & 0xF8) == 0xF0) len = 4;
        if (i + len > text.size()) len = text.size() - i;

        std::string glyph = text.substr(i, len);
        int gw = 0, gh = 0;
        TTF_SizeUTF8(font, glyph.c_str(), &gw, &gh);
        total += gw;
        ++count;
        i += len;
    }
    if (count > 1) total += static_cast<int>(std::round((count - 1) * letterSpacingPx));
    return total;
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

void Renderer::drawIconUsbStorage(int cx, int cy, int size, Color c) {
    // Exact HTML SVG: <rect x="8" y="2.5" width="8" height="5" rx="1"/><path d="M7 7.5h10v10a3 3 0 0 1-3 3h-4a3 3 0 0 1-3-3z"/>
    float s = size / 24.0f;
    float sw = std::max(1.8f, 1.8f * s);
    int topW = static_cast<int>(8 * s);
    int topH = static_cast<int>(5.2f * s);
    int topX = cx - topW / 2;
    int topY = cy - static_cast<int>(9.5f * s);
    strokeRoundedRect(topX, topY, topW, topH, std::max(1, static_cast<int>(1.5f * s)),
                      static_cast<int>(std::round(sw)), c);

    int bodyW = static_cast<int>(10 * s);
    int bodyH = static_cast<int>(13 * s);
    int bodyX = cx - bodyW / 2;
    int bodyY = topY + topH - 1;
    strokeRoundedRect(bodyX, bodyY, bodyW, bodyH, std::max(2, static_cast<int>(3 * s)),
                      static_cast<int>(std::round(sw)), c);
}

void Renderer::drawIconWifi(int cx, int cy, int size, Color c, int bars) {
    // Exact HTML SVG: 3 concentric Wi-Fi arcs + bottom dot
    float s = size / 24.0f;
    float dotY = cy + 7.5f * s;
    fillCircle(cx, static_cast<int>(dotY), std::max(1, static_cast<int>(1.3f * s)), c);

    SDL_SetRenderDrawColor(ren_, c.r, c.g, c.b, c.a);
    const float radii[3] = {5.0f * s, 9.2f * s, 13.4f * s};
    for (int i = 0; i < 3; ++i) {
        if (i + 1 > bars) break;
        float r = radii[i];
        for (float deg = -132.0f; deg <= -48.0f; deg += 1.5f) {
            float rad = deg * PI / 180.0f;
            int px = cx + static_cast<int>(std::round(std::cos(rad) * r));
            int py = static_cast<int>(std::round(dotY + std::sin(rad) * r));
            SDL_Rect pt{px - 1, py - 1, 2, 2};
            SDL_RenderFillRect(ren_, &pt);
        }
    }
}

void Renderer::drawIconSettingsDashed(int cx, int cy, int size, Color c) {
    // Exact HTML SVG: center circle r=3.2, mid ring r=7, outer dashed teeth r=9.4
    float s = size / 24.0f;
    int thick = std::max(1, static_cast<int>(std::round(1.8f * s)));
    strokeCircle(cx, cy, std::max(2, static_cast<int>(std::round(3.4f * s))), thick, c);
    strokeCircle(cx, cy, std::max(4, static_cast<int>(std::round(7.0f * s))), thick, c);

    float rTooth = 9.6f * s;
    for (int i = 0; i < 9; ++i) {
        float a0 = i * (2.0f * PI / 9.0f);
        float a1 = a0 + 0.25f;
        float x1 = cx + std::cos(a0) * rTooth;
        float y1 = cy + std::sin(a0) * rTooth;
        float x2 = cx + std::cos(a1) * rTooth;
        float y2 = cy + std::sin(a1) * rTooth;
        drawThickLine(x1, y1, x2, y2, std::max(2.0f, 2.5f * s), c);
    }
}

void Renderer::drawIconYouTube(int cx, int cy, int widthPx) {
    int bw = widthPx;
    int bh = static_cast<int>(std::round(widthPx * 0.70f));
    fillRoundedRect(cx - bw / 2, cy - bh / 2, bw, bh, std::max(4, bh / 4), {255, 0, 0, 255});
    int triH = bh / 2;
    int x0 = cx - triH / 3;
    for (int dy = -triH / 2; dy <= triH / 2; ++dy) {
        float frac = 1.0f - std::abs(static_cast<float>(dy)) / static_cast<float>(triH / 2 + 0.2f);
        int len = static_cast<int>(triH * 0.90f * frac);
        if (len > 0) drawLine(x0, cy + dy, x0 + len, cy + dy, {255, 255, 255, 255});
    }
}

void Renderer::drawPrimeSmile(int cx, int cy, int widthPx, Color c) {
    // Exact quadratic Bezier smile under "prime video"
    float hw = widthPx * 0.45f;
    float sag = widthPx * 0.14f;
    float thick = std::max(2.0f, widthPx * 0.055f);
    int steps = std::max(24, widthPx / 2);
    float prevX = cx - hw;
    float prevY = cy - sag * 0.2f;
    for (int i = 1; i <= steps; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(steps);
        float omt = 1.0f - t;
        float x = omt * omt * (cx - hw) + 2.0f * omt * t * cx + t * t * (cx + hw);
        float y = omt * omt * (cy - sag * 0.2f) + 2.0f * omt * t * (cy + sag) + t * t * (cy - sag * 0.2f);
        drawThickLine(prevX, prevY, x, y, thick, c);
        prevX = x;
        prevY = y;
    }
}

void Renderer::drawFourPointStar(int cx, int cy, int radiusPx, Color c) {
    int r = std::max(4, radiusPx);
    int d = r * 2 + 2;
    std::string key = "star4:" + std::to_string(r) + ":" + colKey(c);
    SDL_Texture* tex = getOrBuildTexture(key, d, d, [&](std::vector<uint32_t>& px) {
        float mid = d * 0.5f;
        for (int py = 0; py < d; ++py) {
            for (int pxX = 0; pxX < d; ++pxX) {
                float dx = std::abs(pxX + 0.5f - mid) / r;
                float dy = std::abs(py + 0.5f - mid) / r;
                // Concave astroid-like 4-point star
                float v = std::pow(dx, 0.55f) + std::pow(dy, 0.55f);
                if (v <= 1.05f) {
                    float aa = std::clamp((1.05f - v) * 8.0f, 0.0f, 1.0f);
                    uint8_t a = static_cast<uint8_t>(c.a * aa);
                    px[static_cast<size_t>(py) * d + pxX] =
                        (static_cast<uint32_t>(a) << 24) | (static_cast<uint32_t>(c.r) << 16) |
                        (static_cast<uint32_t>(c.g) << 8) | static_cast<uint32_t>(c.b);
                }
            }
        }
    });
    if (tex) {
        SDL_Rect dst{cx - d / 2, cy - d / 2, d, d};
        SDL_RenderCopy(ren_, tex, nullptr, &dst);
    }
}

void Renderer::drawIconStoreBag(int cx, int cy, int size, Color c) {
    float s = size / 24.0f;
    float th = std::max(1.8f, 2.0f * s);
    // Bag trapezoid: (5,8)-(19,8)-(18,20)-(6,20)
    float xL1 = cx - 7.0f * s, xR1 = cx + 7.0f * s;
    float xL2 = cx - 6.0f * s, xR2 = cx + 6.0f * s;
    float yTop = cy - 4.0f * s, yBot = cy + 8.0f * s;
    drawThickLine(xL1, yTop, xR1, yTop, th, c);
    drawThickLine(xR1, yTop, xR2, yBot, th, c);
    drawThickLine(xR2, yBot, xL2, yBot, th, c);
    drawThickLine(xL2, yBot, xL1, yTop, th, c);
    // Handle arc
    float hr = 3.2f * s;
    for (int deg = 180; deg <= 360; deg += 8) {
        float rad = deg * PI / 180.0f;
        float px = cx + std::cos(rad) * hr;
        float py = yTop + std::sin(rad) * hr;
        fillCircle(static_cast<int>(std::round(px)), static_cast<int>(std::round(py)), std::max(1, static_cast<int>(th * 0.5f)), c);
    }
}

void Renderer::drawSettingIcon(SettingIcon icon, int cx, int cy, int size, Color c) {
    float s = size / 24.0f;
    float th = std::max(1.6f, 1.9f * s);
    int r;

    switch (icon) {
        case SettingIcon::Network:
        case SettingIcon::WifiSignal:
            drawIconWifi(cx, cy, size, c, 3);
            break;

        case SettingIcon::Display: {
            int w = static_cast<int>(18 * s);
            int h = static_cast<int>(12 * s);
            strokeRoundedRect(cx - w / 2, cy - h / 2 - static_cast<int>(2 * s), w, h,
                              std::max(2, static_cast<int>(2 * s)), static_cast<int>(std::round(th)), c);
            drawThickLine(cx, cy + h / 2 - 2 * s, cx, cy + h / 2 + 2.5f * s, th, c);
            drawThickLine(cx - 4.5f * s, cy + h / 2 + 2.5f * s, cx + 4.5f * s, cy + h / 2 + 2.5f * s, th, c);
            break;
        }

        case SettingIcon::Wallpaper: {
            int w = static_cast<int>(18 * s);
            int h = static_cast<int>(14 * s);
            int x0 = cx - w / 2, y0 = cy - h / 2;
            strokeRoundedRect(x0, y0, w, h, std::max(2, static_cast<int>(2.5f * s)),
                              static_cast<int>(std::round(th)), c);
            fillCircle(x0 + static_cast<int>(5 * s), y0 + static_cast<int>(4.5f * s), std::max(1, static_cast<int>(1.5f * s)), c);
            drawThickLine(x0 + 2.5f * s, y0 + h - 3 * s, cx - 1 * s, cy + 0.5f * s, th, c);
            drawThickLine(cx - 1 * s, cy + 0.5f * s, cx + 2.5f * s, y0 + h - 3 * s, th, c);
            drawThickLine(cx + 1.5f * s, cy + 2 * s, cx + 5.5f * s, cy - 1 * s, th, c);
            drawThickLine(cx + 5.5f * s, cy - 1 * s, x0 + w - 2.5f * s, y0 + h - 3 * s, th, c);
            break;
        }

        case SettingIcon::Picture: {
            // 3 precision horizontal slider tracks with knobs
            for (int row = -1; row <= 1; ++row) {
                float ry = cy + row * 5.2f * s;
                drawThickLine(cx - 8 * s, ry, cx + 8 * s, ry, std::max(1.4f, 1.6f * s), c);
                float kx = cx + (row == 0 ? 3.5f : (row == -1 ? -3.0f : 0.0f)) * s;
                fillCircle(static_cast<int>(std::round(kx)), static_cast<int>(std::round(ry)),
                           std::max(2, static_cast<int>(2.3f * s)), c);
            }
            break;
        }

        case SettingIcon::Sound:
        case SettingIcon::Speaker: {
            float sx = cx - 5.5f * s;
            drawThickLine(sx - 2 * s, cy - 3 * s, sx + 0.5f * s, cy - 3 * s, th, c);
            drawThickLine(sx + 0.5f * s, cy - 3 * s, sx + 5 * s, cy - 6.5f * s, th, c);
            drawThickLine(sx + 5 * s, cy - 6.5f * s, sx + 5 * s, cy + 6.5f * s, th, c);
            drawThickLine(sx + 5 * s, cy + 6.5f * s, sx + 0.5f * s, cy + 3 * s, th, c);
            drawThickLine(sx + 0.5f * s, cy + 3 * s, sx - 2 * s, cy + 3 * s, th, c);
            drawThickLine(sx - 2 * s, cy + 3 * s, sx - 2 * s, cy - 3 * s, th, c);
            for (int ring = 1; ring <= 2; ++ring) {
                float ar = (3.5f + ring * 3.2f) * s;
                for (float deg = -42.0f; deg <= 42.0f; deg += 6.0f) {
                    float rad = deg * PI / 180.0f;
                    int px = static_cast<int>(std::round(cx + 1.5f * s + std::cos(rad) * ar));
                    int py = static_cast<int>(std::round(cy + std::sin(rad) * ar));
                    fillCircle(px, py, 1, c);
                }
            }
            break;
        }

        case SettingIcon::Apps: {
            int box = std::max(4, static_cast<int>(7.0f * s));
            int gap = std::max(2, static_cast<int>(3.0f * s));
            int rr = std::max(1, static_cast<int>(2.0f * s));
            int tk = std::max(1, static_cast<int>(std::round(th)));
            strokeRoundedRect(cx - box - gap / 2, cy - box - gap / 2, box, box, rr, tk, c);
            strokeRoundedRect(cx + gap / 2, cy - box - gap / 2, box, box, rr, tk, c);
            strokeRoundedRect(cx - box - gap / 2, cy + gap / 2, box, box, rr, tk, c);
            strokeRoundedRect(cx + gap / 2, cy + gap / 2, box, box, rr, tk, c);
            break;
        }

        case SettingIcon::Storage:
            drawIconUsbStorage(cx, cy, size, c);
            break;

        case SettingIcon::Accessibility: {
            r = std::max(4, static_cast<int>(9.0f * s));
            strokeCircle(cx, cy, r, static_cast<int>(std::round(th)), c);
            fillCircle(cx, cy - static_cast<int>(3.5f * s), std::max(1, static_cast<int>(1.6f * s)), c);
            drawThickLine(cx - 4.5f * s, cy - 0.5f * s, cx + 4.5f * s, cy - 0.5f * s, th, c);
            drawThickLine(cx, cy - 0.5f * s, cx, cy + 2.5f * s, th, c);
            drawThickLine(cx, cy + 2.5f * s, cx - 2.8f * s, cy + 6.0f * s, th, c);
            drawThickLine(cx, cy + 2.5f * s, cx + 2.8f * s, cy + 6.0f * s, th, c);
            break;
        }

        case SettingIcon::Privacy: {
            // Precision shield
            drawThickLine(cx, cy - 8.5f * s, cx + 7 * s, cy - 5.5f * s, th, c);
            drawThickLine(cx, cy - 8.5f * s, cx - 7 * s, cy - 5.5f * s, th, c);
            drawThickLine(cx - 7 * s, cy - 5.5f * s, cx - 6 * s, cy + 2.5f * s, th, c);
            drawThickLine(cx + 7 * s, cy - 5.5f * s, cx + 6 * s, cy + 2.5f * s, th, c);
            drawThickLine(cx - 6 * s, cy + 2.5f * s, cx, cy + 8.5f * s, th, c);
            drawThickLine(cx + 6 * s, cy + 2.5f * s, cx, cy + 8.5f * s, th, c);
            fillCircle(cx, cy - static_cast<int>(0.5f * s), std::max(1, static_cast<int>(1.8f * s)), c);
            break;
        }

        case SettingIcon::System:
            drawIconSettingsDashed(cx, cy, size, c);
            break;

        case SettingIcon::About: {
            r = std::max(4, static_cast<int>(9.0f * s));
            strokeCircle(cx, cy, r, static_cast<int>(std::round(th)), c);
            fillCircle(cx, cy - static_cast<int>(3.8f * s), std::max(1, static_cast<int>(1.3f * s)), c);
            drawThickLine(cx, cy - 0.5f * s, cx, cy + 4.8f * s, th, c);
            break;
        }

        case SettingIcon::Gamepad: {
            int w = static_cast<int>(18 * s);
            int h = static_cast<int>(11 * s);
            strokeRoundedRect(cx - w / 2, cy - h / 2, w, h, std::max(3, h / 2), static_cast<int>(std::round(th)), c);
            drawThickLine(cx - 5 * s, cy, cx - 2 * s, cy, th, c);
            drawThickLine(cx - 3.5f * s, cy - 1.5f * s, cx - 3.5f * s, cy + 1.5f * s, th, c);
            fillCircle(cx + static_cast<int>(4 * s), cy - static_cast<int>(1.5f * s), 1, c);
            fillCircle(cx + static_cast<int>(5.5f * s), cy + static_cast<int>(1.5f * s), 1, c);
            break;
        }

        case SettingIcon::Keyboard: {
            int w = static_cast<int>(18 * s);
            int h = static_cast<int>(12 * s);
            strokeRoundedRect(cx - w / 2, cy - h / 2, w, h, std::max(2, static_cast<int>(2.5f * s)),
                              static_cast<int>(std::round(th)), c);
            drawThickLine(cx - 5 * s, cy + 2.5f * s, cx + 5 * s, cy + 2.5f * s, std::max(1.4f, 1.5f * s), c);
            for (int k = -2; k <= 2; ++k) {
                fillCircle(cx + static_cast<int>(k * 2.8f * s), cy - static_cast<int>(2 * s), 1, c);
            }
            break;
        }

        case SettingIcon::None:
        default:
            break;
    }
}

} // namespace tvos
