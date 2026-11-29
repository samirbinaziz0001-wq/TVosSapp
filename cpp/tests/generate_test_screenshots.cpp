// Pure C++20 Test Screenshot Generator for TVosSapp
// Renders 5 full 1920x1080 1:1 HTML-parity verification frames into test_screenshots/ & public/test_screenshots/

#include "../src/default_wallpaper.hpp"
#include "../src/types.hpp"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_FAILURE_STRINGS
#include "../third_party/stb_image.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

namespace fs = std::filesystem;

namespace {

constexpr float PI = 3.14159265358979f;

struct RGBA {
    uint8_t r, g, b, a;
};

struct GradStop {
    float pos;
    RGBA c;
};

struct DrawTextOp {
    std::string str;
    int x;
    int y;
    int px;
    RGBA c;
    std::string fontPath;
    std::string gravity;
};

RGBA sampleStops(const std::vector<GradStop>& stops, float t) {
    if (stops.empty()) return {255, 255, 255, 255};
    if (t <= stops.front().pos) return stops.front().c;
    if (t >= stops.back().pos) return stops.back().c;
    for (size_t i = 0; i + 1 < stops.size(); ++i) {
        if (t >= stops[i].pos && t <= stops[i + 1].pos) {
            float span = std::max(0.0001f, stops[i + 1].pos - stops[i].pos);
            float f = (t - stops[i].pos) / span;
            return {
                static_cast<uint8_t>(stops[i].c.r + (stops[i + 1].c.r - stops[i].c.r) * f),
                static_cast<uint8_t>(stops[i].c.g + (stops[i + 1].c.g - stops[i].c.g) * f),
                static_cast<uint8_t>(stops[i].c.b + (stops[i + 1].c.b - stops[i].c.b) * f),
                static_cast<uint8_t>(stops[i].c.a + (stops[i + 1].c.a - stops[i].c.a) * f)
            };
        }
    }
    return stops.back().c;
}

float sdRoundedBox(float px, float py, float halfW, float halfH, float r) {
    float qx = std::abs(px) - (halfW - r);
    float qy = std::abs(py) - (halfH - r);
    return std::hypot(std::max(qx, 0.0f), std::max(qy, 0.0f)) + std::min(std::max(qx, qy), 0.0f) - r;
}

const std::string F_LIGHT = "cpp/assets/fonts/Outfit-Light.ttf";
const std::string F_REG   = "cpp/assets/fonts/Outfit-Regular.ttf";
const std::string F_MED   = "cpp/assets/fonts/Outfit-Medium.ttf";
const std::string F_SEMI  = "cpp/assets/fonts/Outfit-SemiBold.ttf";
const std::string F_BEBAS = "cpp/assets/fonts/BebasNeue-Regular.ttf";
const std::string F_MONO  = "/usr/share/fonts/truetype/jetbrains-mono/JetBrainsMono-Regular.ttf";

struct Frame {
    int w = 1920;
    int h = 1080;
    std::vector<uint8_t> rgb;
    std::vector<DrawTextOp> textOps;

    Frame() : rgb(static_cast<size_t>(w) * h * 3, 0) {}

    void blendPixel(int x, int y, RGBA c) {
        if (x < 0 || y < 0 || x >= w || y >= h || c.a == 0) return;
        size_t idx = (static_cast<size_t>(y) * w + x) * 3;
        if (c.a == 255) {
            rgb[idx] = c.r;
            rgb[idx + 1] = c.g;
            rgb[idx + 2] = c.b;
            return;
        }
        float a = c.a / 255.0f;
        float inv = 1.0f - a;
        rgb[idx]     = static_cast<uint8_t>(rgb[idx] * inv + c.r * a);
        rgb[idx + 1] = static_cast<uint8_t>(rgb[idx + 1] * inv + c.g * a);
        rgb[idx + 2] = static_cast<uint8_t>(rgb[idx + 2] * inv + c.b * a);
    }

    void drawDefaultWallpaper(bool settingsBackdrop) {
        int tw = 0, th = 0, comp = 0;
        stbi_uc* img = stbi_load_from_memory(
            tvos::DEFAULT_WP_JPG, static_cast<int>(tvos::DEFAULT_WP_JPG_LEN), &tw, &th, &comp, 3);
        if (img && tw > 0 && th > 0) {
            float srcAspect = static_cast<float>(tw) / static_cast<float>(th);
            float dstAspect = static_cast<float>(w) / static_cast<float>(h);
            float scale = (srcAspect > dstAspect)
                ? static_cast<float>(th) / h
                : static_cast<float>(tw) / w;
            float ox = (tw - w * scale) * 0.5f;
            float oy = (th - h * scale) * 0.5f;

            for (int y = 0; y < h; ++y) {
                float sy = std::clamp(oy + y * scale, 0.0f, static_cast<float>(th - 1));
                int y0 = static_cast<int>(sy);
                int y1 = std::min(th - 1, y0 + 1);
                float fy = sy - y0;
                for (int x = 0; x < w; ++x) {
                    float sx = std::clamp(ox + x * scale, 0.0f, static_cast<float>(tw - 1));
                    int x0 = static_cast<int>(sx);
                    int x1 = std::min(tw - 1, x0 + 1);
                    float fx = sx - x0;

                    size_t i00 = (static_cast<size_t>(y0) * tw + x0) * 3;
                    size_t i10 = (static_cast<size_t>(y0) * tw + x1) * 3;
                    size_t i01 = (static_cast<size_t>(y1) * tw + x0) * 3;
                    size_t i11 = (static_cast<size_t>(y1) * tw + x1) * 3;

                    size_t out = (static_cast<size_t>(y) * w + x) * 3;
                    for (int ch = 0; ch < 3; ++ch) {
                        float top = img[i00 + ch] * (1.0f - fx) + img[i10 + ch] * fx;
                        float bot = img[i01 + ch] * (1.0f - fx) + img[i11 + ch] * fx;
                        rgb[out + ch] = static_cast<uint8_t>(top * (1.0f - fy) + bot * fy);
                    }
                }
            }
            stbi_image_free(img);
        }

        if (settingsBackdrop) {
            // Exact #bg:after gradient: rgba(4,6,14,.50) -> rgba(4,6,14,.68)
            for (int y = 0; y < h; ++y) {
                float t = static_cast<float>(y) / (h - 1);
                uint8_t a = static_cast<uint8_t>(128.0f + t * 45.0f);
                for (int x = 0; x < w; ++x) {
                    blendPixel(x, y, {4, 6, 14, a});
                }
            }
        } else {
            // Exact .hv dual gradient:
            // to top: rgba(0,0,0,.6), transparent 38%
            // to right: rgba(0,0,0,.3), transparent 30%
            int botStart = static_cast<int>(h * 0.62f);
            int leftEnd = static_cast<int>(w * 0.30f);
            for (int y = 0; y < h; ++y) {
                float fb = (y >= botStart) ? static_cast<float>(y - botStart) / (h - botStart) : 0.0f;
                uint8_t ab = static_cast<uint8_t>(fb * 153.0f);
                for (int x = 0; x < w; ++x) {
                    if (ab > 0) blendPixel(x, y, {0, 0, 0, ab});
                    if (x < leftEnd) {
                        float fl = 1.0f - static_cast<float>(x) / leftEnd;
                        uint8_t al = static_cast<uint8_t>(fl * 77.0f);
                        if (al > 0) blendPixel(x, y, {0, 0, 0, al});
                    }
                }
            }
        }
    }

    void fillRect(int x, int y, int rw, int rh, RGBA c) {
        int x0 = std::max(0, x), y0 = std::max(0, y);
        int x1 = std::min(w, x + rw), y1 = std::min(h, y + rh);
        for (int py = y0; py < y1; ++py)
            for (int px = x0; px < x1; ++px)
                blendPixel(px, py, c);
    }

    void fillRoundedRect(int x, int y, int rw, int rh, int rad, RGBA c) {
        rad = std::min(rad, std::min(rw / 2, rh / 2));
        int x0 = std::max(0, x), y0 = std::max(0, y);
        int x1 = std::min(w, x + rw), y1 = std::min(h, y + rh);
        float hw = rw * 0.5f, hh = rh * 0.5f, rr = static_cast<float>(rad);
        for (int py = y0; py < y1; ++py) {
            float cy = (py - y + 0.5f) - hh;
            for (int px = x0; px < x1; ++px) {
                float cx = (px - x + 0.5f) - hw;
                float d = sdRoundedBox(cx, cy, hw, hh, rr);
                if (d < 0.7f) {
                    float aa = std::clamp(0.7f - d, 0.0f, 1.0f);
                    RGBA p = c;
                    p.a = static_cast<uint8_t>(c.a * aa);
                    blendPixel(px, py, p);
                }
            }
        }
    }

    void fillGradientRoundedRect(int x, int y, int rw, int rh, int rad,
                                 const std::vector<GradStop>& stops, float angleDeg) {
        rad = std::min(rad, std::min(rw / 2, rh / 2));
        int x0 = std::max(0, x), y0 = std::max(0, y);
        int x1 = std::min(w, x + rw), y1 = std::min(h, y + rh);
        float angle = angleDeg * PI / 180.0f;
        float dx = std::sin(angle), dy = -std::cos(angle);
        float denom = std::max(0.001f, std::abs(dx) + std::abs(dy));
        float hw = rw * 0.5f, hh = rh * 0.5f, rr = static_cast<float>(rad);

        for (int py = y0; py < y1; ++py) {
            float cy = (py - y + 0.5f) - hh;
            float ny = (py - y + 0.5f) / rh - 0.5f;
            for (int px = x0; px < x1; ++px) {
                float cx = (px - x + 0.5f) - hw;
                float d = sdRoundedBox(cx, cy, hw, hh, rr);
                if (d < 0.7f) {
                    float nx = (px - x + 0.5f) / rw - 0.5f;
                    float t = std::clamp((nx * dx + ny * dy) / denom + 0.5f, 0.0f, 1.0f);
                    RGBA c = sampleStops(stops, t);
                    c.a = static_cast<uint8_t>(c.a * std::clamp(0.7f - d, 0.0f, 1.0f));
                    blendPixel(px, py, c);
                }
            }
        }
    }

    void strokeRoundedRect(int x, int y, int rw, int rh, int rad, int thickness, RGBA c) {
        rad = std::min(rad, std::min(rw / 2, rh / 2));
        int x0 = std::max(0, x), y0 = std::max(0, y);
        int x1 = std::min(w, x + rw), y1 = std::min(h, y + rh);
        float hw = rw * 0.5f, hh = rh * 0.5f, rr = static_cast<float>(rad), th = static_cast<float>(thickness);
        for (int py = y0; py < y1; ++py) {
            float cy = (py - y + 0.5f) - hh;
            for (int px = x0; px < x1; ++px) {
                float cx = (px - x + 0.5f) - hw;
                float d = sdRoundedBox(cx, cy, hw, hh, rr);
                if (d <= 0.6f && d >= -th - 0.6f) {
                    float aOut = std::clamp(0.6f - d, 0.0f, 1.0f);
                    float aIn = std::clamp(d + th + 0.6f, 0.0f, 1.0f);
                    RGBA p = c;
                    p.a = static_cast<uint8_t>(c.a * std::min(aOut, aIn));
                    blendPixel(px, py, p);
                }
            }
        }
    }

    void fillGlassCard(int x, int y, int rw, int rh, int rad, RGBA fill, RGBA border,
                       bool focused, RGBA accent, int borderPx = 1, int focusBorderPx = 2) {
        if (focused) {
            fillRoundedRect(x - 6, y - 6, rw + 12, rh + 12, rad + 5, {accent.r, accent.g, accent.b, 35});
            fillRoundedRect(x - 3, y - 3, rw + 6, rh + 6, rad + 3, {accent.r, accent.g, accent.b, 65});
        }
        fillRoundedRect(x, y, rw, rh, rad, fill);
        if (focused) strokeRoundedRect(x, y, rw, rh, rad, std::max(2, focusBorderPx), accent);
        else if (border.a > 0 && borderPx > 0) strokeRoundedRect(x, y, rw, rh, rad, borderPx, border);
    }

    void fillCircle(int cx, int cy, float r, RGBA c) {
        int rCeil = static_cast<int>(std::ceil(r)) + 1;
        for (int py = std::max(0, cy - rCeil); py <= std::min(h - 1, cy + rCeil); ++py) {
            for (int px = std::max(0, cx - rCeil); px <= std::min(w - 1, cx + rCeil); ++px) {
                float d = std::hypot(static_cast<float>(px - cx), static_cast<float>(py - cy));
                if (d <= r + 0.6f) {
                    RGBA p = c;
                    p.a = static_cast<uint8_t>(c.a * std::clamp(r + 0.6f - d, 0.0f, 1.0f));
                    blendPixel(px, py, p);
                }
            }
        }
    }

    void strokeCircle(int cx, int cy, float r, float thick, RGBA c) {
        int rCeil = static_cast<int>(std::ceil(r)) + 2;
        float rIn = std::max(0.0f, r - thick);
        for (int py = std::max(0, cy - rCeil); py <= std::min(h - 1, cy + rCeil); ++py) {
            for (int px = std::max(0, cx - rCeil); px <= std::min(w - 1, cx + rCeil); ++px) {
                float d = std::hypot(static_cast<float>(px - cx), static_cast<float>(py - cy));
                if (d <= r + 0.6f && d >= rIn - 0.6f) {
                    float aOut = std::clamp(r + 0.6f - d, 0.0f, 1.0f);
                    float aIn = std::clamp(d - rIn + 0.6f, 0.0f, 1.0f);
                    RGBA p = c;
                    p.a = static_cast<uint8_t>(c.a * std::min(aOut, aIn));
                    blendPixel(px, py, p);
                }
            }
        }
    }

    void drawThickLine(float x1, float y1, float x2, float y2, float thick, RGBA c) {
        float dx = x2 - x1, dy = y2 - y1;
        float len = std::hypot(dx, dy);
        int steps = std::max(2, static_cast<int>(len * 2.0f));
        float rad = std::max(0.8f, thick * 0.5f);
        for (int i = 0; i <= steps; ++i) {
            float t = static_cast<float>(i) / steps;
            fillCircle(static_cast<int>(std::round(x1 + dx * t)),
                       static_cast<int>(std::round(y1 + dy * t)), rad, c);
        }
    }

    void drawConicRing(int cx, int cy, int outerR, int innerR, RGBA accent) {
        std::vector<GradStop> stops = {
            {0.00f, accent},
            {0.33f, {53, 224, 192, 255}},
            {0.66f, {177, 60, 255, 255}},
            {1.00f, accent}
        };
        for (int py = cy - outerR - 1; py <= cy + outerR + 1; ++py) {
            for (int px = cx - outerR - 1; px <= cx + outerR + 1; ++px) {
                float dx = static_cast<float>(px - cx);
                float dy = static_cast<float>(py - cy);
                float d = std::hypot(dx, dy);
                if (d <= outerR + 0.6f && d >= innerR - 0.6f) {
                    float aOut = std::clamp(outerR + 0.6f - d, 0.0f, 1.0f);
                    float aIn = (innerR <= 0) ? 1.0f : std::clamp(d - innerR + 0.6f, 0.0f, 1.0f);
                    float deg = std::fmod(std::atan2(dy, dx) * 180.0f / PI + 360.0f + 200.0f, 360.0f);
                    RGBA c = sampleStops(stops, deg / 360.0f);
                    c.a = static_cast<uint8_t>(255.0f * std::min(aOut, aIn));
                    blendPixel(px, py, c);
                }
            }
        }
    }

    void drawIconUsbStorage(int cx, int cy, int size, RGBA c) {
        float s = size / 24.0f;
        int sw = std::max(2, static_cast<int>(std::round(1.9f * s)));
        int topW = static_cast<int>(8 * s), topH = static_cast<int>(5.2f * s);
        int topX = cx - topW / 2, topY = cy - static_cast<int>(9.5f * s);
        strokeRoundedRect(topX, topY, topW, topH, std::max(2, static_cast<int>(1.5f * s)), sw, c);
        int bodyW = static_cast<int>(10 * s), bodyH = static_cast<int>(13 * s);
        strokeRoundedRect(cx - bodyW / 2, topY + topH - 1, bodyW, bodyH, std::max(3, static_cast<int>(3 * s)), sw, c);
    }

    void drawIconWifi(int cx, int cy, int size, RGBA c) {
        float s = size / 24.0f;
        float dotY = cy + 7.5f * s;
        fillCircle(cx, static_cast<int>(dotY), std::max(1.5f, 1.4f * s), c);
        const float radii[3] = {5.0f * s, 9.2f * s, 13.4f * s};
        for (float r : radii) {
            for (float deg = -132.0f; deg <= -48.0f; deg += 2.0f) {
                float rad = deg * PI / 180.0f;
                fillCircle(cx + static_cast<int>(std::round(std::cos(rad) * r)),
                           static_cast<int>(std::round(dotY + std::sin(rad) * r)),
                           std::max(1.0f, 0.95f * s), c);
            }
        }
    }

    void drawIconSettingsDashed(int cx, int cy, int size, RGBA c) {
        float s = size / 24.0f;
        float th = std::max(1.8f, 1.9f * s);
        strokeCircle(cx, cy, 3.4f * s, th, c);
        strokeCircle(cx, cy, 7.0f * s, th, c);
        float rTooth = 9.6f * s;
        for (int i = 0; i < 9; ++i) {
            float a0 = i * (2.0f * PI / 9.0f), a1 = a0 + 0.25f;
            drawThickLine(cx + std::cos(a0) * rTooth, cy + std::sin(a0) * rTooth,
                          cx + std::cos(a1) * rTooth, cy + std::sin(a1) * rTooth, 2.5f * s, c);
        }
    }

    void drawIconYouTube(int cx, int cy, int widthPx) {
        int bw = widthPx, bh = static_cast<int>(std::round(widthPx * 0.70f));
        fillRoundedRect(cx - bw / 2, cy - bh / 2, bw, bh, std::max(5, bh / 4), {255, 0, 0, 255});
        int triH = bh / 2;
        int x0 = cx - triH / 3;
        for (int dy = -triH / 2; dy <= triH / 2; ++dy) {
            float frac = 1.0f - std::abs(static_cast<float>(dy)) / static_cast<float>(triH / 2 + 0.2f);
            int len = static_cast<int>(triH * 0.90f * frac);
            for (int dx = 0; dx < len; ++dx) blendPixel(x0 + dx, cy + dy, {255, 255, 255, 255});
        }
    }

    void drawPrimeSmile(int cx, int cy, int widthPx, RGBA c) {
        float hw = widthPx * 0.45f, sag = widthPx * 0.14f, thick = std::max(2.2f, widthPx * 0.055f);
        float px0 = cx - hw, py0 = cy - sag * 0.2f;
        for (int i = 1; i <= 36; ++i) {
            float t = i / 36.0f, omt = 1.0f - t;
            float x = omt * omt * (cx - hw) + 2.0f * omt * t * cx + t * t * (cx + hw);
            float y = omt * omt * (cy - sag * 0.2f) + 2.0f * omt * t * (cy + sag) + t * t * (cy - sag * 0.2f);
            drawThickLine(px0, py0, x, y, thick, c);
            px0 = x; py0 = y;
        }
    }

    void drawFourPointStar(int cx, int cy, int radiusPx, RGBA c) {
        int r = std::max(5, radiusPx);
        for (int py = cy - r; py <= cy + r; ++py) {
            for (int px = cx - r; px <= cx + r; ++px) {
                float dx = std::abs(static_cast<float>(px - cx)) / r;
                float dy = std::abs(static_cast<float>(py - cy)) / r;
                float v = std::pow(dx, 0.55f) + std::pow(dy, 0.55f);
                if (v <= 1.05f) {
                    RGBA p = c;
                    p.a = static_cast<uint8_t>(c.a * std::clamp((1.05f - v) * 8.0f, 0.0f, 1.0f));
                    blendPixel(px, py, p);
                }
            }
        }
    }

    void drawIconStoreBag(int cx, int cy, int size, RGBA c) {
        float s = size / 24.0f;
        float th = std::max(2.0f, 2.1f * s);
        float xL1 = cx - 7.0f * s, xR1 = cx + 7.0f * s;
        float xL2 = cx - 6.0f * s, xR2 = cx + 6.0f * s;
        float yTop = cy - 4.0f * s, yBot = cy + 8.0f * s;
        drawThickLine(xL1, yTop, xR1, yTop, th, c);
        drawThickLine(xR1, yTop, xR2, yBot, th, c);
        drawThickLine(xR2, yBot, xL2, yBot, th, c);
        drawThickLine(xL2, yBot, xL1, yTop, th, c);
        float hr = 3.2f * s;
        for (int deg = 180; deg <= 360; deg += 6) {
            float rad = deg * PI / 180.0f;
            fillCircle(static_cast<int>(std::round(cx + std::cos(rad) * hr)),
                       static_cast<int>(std::round(yTop + std::sin(rad) * hr)), th * 0.5f, c);
        }
    }

    void drawSettingIcon(tvos::SettingIcon icon, int cx, int cy, int size, RGBA c) {
        float s = size / 24.0f;
        float th = std::max(1.7f, 1.9f * s);
        switch (icon) {
            case tvos::SettingIcon::Network:
            case tvos::SettingIcon::WifiSignal:
                drawIconWifi(cx, cy, size, c);
                break;
            case tvos::SettingIcon::Display: {
                int bw = static_cast<int>(18 * s), bh = static_cast<int>(12 * s);
                strokeRoundedRect(cx - bw / 2, cy - bh / 2 - static_cast<int>(2 * s), bw, bh,
                                  std::max(2, static_cast<int>(2 * s)), static_cast<int>(std::round(th)), c);
                drawThickLine(cx, cy + bh / 2 - 2 * s, cx, cy + bh / 2 + 2.5f * s, th, c);
                drawThickLine(cx - 4.5f * s, cy + bh / 2 + 2.5f * s, cx + 4.5f * s, cy + bh / 2 + 2.5f * s, th, c);
                break;
            }
            case tvos::SettingIcon::Wallpaper: {
                int bw = static_cast<int>(18 * s), bh = static_cast<int>(14 * s);
                int x0 = cx - bw / 2, y0 = cy - bh / 2;
                strokeRoundedRect(x0, y0, bw, bh, std::max(2, static_cast<int>(2.5f * s)),
                                  static_cast<int>(std::round(th)), c);
                fillCircle(x0 + static_cast<int>(5 * s), y0 + static_cast<int>(4.5f * s), 1.5f * s, c);
                drawThickLine(x0 + 2.5f * s, y0 + bh - 3 * s, cx - 1 * s, cy + 0.5f * s, th, c);
                drawThickLine(cx - 1 * s, cy + 0.5f * s, cx + 2.5f * s, y0 + bh - 3 * s, th, c);
                drawThickLine(cx + 1.5f * s, cy + 2 * s, cx + 5.5f * s, cy - 1 * s, th, c);
                drawThickLine(cx + 5.5f * s, cy - 1 * s, x0 + bw - 2.5f * s, y0 + bh - 3 * s, th, c);
                break;
            }
            case tvos::SettingIcon::Picture: {
                for (int row = -1; row <= 1; ++row) {
                    float ry = cy + row * 5.2f * s;
                    drawThickLine(cx - 8 * s, ry, cx + 8 * s, ry, std::max(1.4f, 1.6f * s), c);
                    float kx = cx + (row == 0 ? 3.5f : (row == -1 ? -3.0f : 0.0f)) * s;
                    fillCircle(static_cast<int>(std::round(kx)), static_cast<int>(std::round(ry)), 2.3f * s, c);
                }
                break;
            }
            case tvos::SettingIcon::Sound:
            case tvos::SettingIcon::Speaker: {
                float sx = cx - 5.5f * s;
                drawThickLine(sx - 2 * s, cy - 3 * s, sx + 0.5f * s, cy - 3 * s, th, c);
                drawThickLine(sx + 0.5f * s, cy - 3 * s, sx + 5 * s, cy - 6.5f * s, th, c);
                drawThickLine(sx + 5 * s, cy - 6.5f * s, sx + 5 * s, cy + 6.5f * s, th, c);
                drawThickLine(sx + 5 * s, cy + 6.5f * s, sx + 0.5f * s, cy + 3 * s, th, c);
                drawThickLine(sx + 0.5f * s, cy + 3 * s, sx - 2 * s, cy + 3 * s, th, c);
                drawThickLine(sx - 2 * s, cy + 3 * s, sx - 2 * s, cy - 3 * s, th, c);
                for (int ring = 1; ring <= 2; ++ring) {
                    float ar = (3.5f + ring * 3.2f) * s;
                    for (float deg = -42.0f; deg <= 42.0f; deg += 5.0f) {
                        float rad = deg * PI / 180.0f;
                        fillCircle(static_cast<int>(std::round(cx + 1.5f * s + std::cos(rad) * ar)),
                                   static_cast<int>(std::round(cy + std::sin(rad) * ar)), 1.0f * s, c);
                    }
                }
                break;
            }
            case tvos::SettingIcon::Apps: {
                int box = std::max(4, static_cast<int>(7.0f * s));
                int gap = std::max(2, static_cast<int>(3.0f * s));
                int rr = std::max(1, static_cast<int>(2.0f * s));
                int tk = static_cast<int>(std::round(th));
                strokeRoundedRect(cx - box - gap / 2, cy - box - gap / 2, box, box, rr, tk, c);
                strokeRoundedRect(cx + gap / 2, cy - box - gap / 2, box, box, rr, tk, c);
                strokeRoundedRect(cx - box - gap / 2, cy + gap / 2, box, box, rr, tk, c);
                strokeRoundedRect(cx + gap / 2, cy + gap / 2, box, box, rr, tk, c);
                break;
            }
            case tvos::SettingIcon::Storage:
                drawIconUsbStorage(cx, cy, size, c);
                break;
            case tvos::SettingIcon::Accessibility: {
                strokeCircle(cx, cy, 9.0f * s, th, c);
                fillCircle(cx, cy - static_cast<int>(3.5f * s), 1.6f * s, c);
                drawThickLine(cx - 4.5f * s, cy - 0.5f * s, cx + 4.5f * s, cy - 0.5f * s, th, c);
                drawThickLine(cx, cy - 0.5f * s, cx, cy + 2.5f * s, th, c);
                drawThickLine(cx, cy + 2.5f * s, cx - 2.8f * s, cy + 6.0f * s, th, c);
                drawThickLine(cx, cy + 2.5f * s, cx + 2.8f * s, cy + 6.0f * s, th, c);
                break;
            }
            case tvos::SettingIcon::Privacy: {
                drawThickLine(cx, cy - 8.5f * s, cx + 7 * s, cy - 5.5f * s, th, c);
                drawThickLine(cx, cy - 8.5f * s, cx - 7 * s, cy - 5.5f * s, th, c);
                drawThickLine(cx - 7 * s, cy - 5.5f * s, cx - 6 * s, cy + 2.5f * s, th, c);
                drawThickLine(cx + 7 * s, cy - 5.5f * s, cx + 6 * s, cy + 2.5f * s, th, c);
                drawThickLine(cx - 6 * s, cy + 2.5f * s, cx, cy + 8.5f * s, th, c);
                drawThickLine(cx + 6 * s, cy + 2.5f * s, cx, cy + 8.5f * s, th, c);
                fillCircle(cx, cy - static_cast<int>(0.5f * s), 1.8f * s, c);
                break;
            }
            case tvos::SettingIcon::System:
                drawIconSettingsDashed(cx, cy, size, c);
                break;
            case tvos::SettingIcon::About: {
                strokeCircle(cx, cy, 9.0f * s, th, c);
                fillCircle(cx, cy - static_cast<int>(3.8f * s), 1.4f * s, c);
                drawThickLine(cx, cy - 0.5f * s, cx, cy + 4.8f * s, th, c);
                break;
            }
            case tvos::SettingIcon::Gamepad: {
                int bw = static_cast<int>(18 * s), bh = static_cast<int>(11 * s);
                strokeRoundedRect(cx - bw / 2, cy - bh / 2, bw, bh, std::max(3, bh / 2), static_cast<int>(std::round(th)), c);
                drawThickLine(cx - 5 * s, cy, cx - 2 * s, cy, th, c);
                drawThickLine(cx - 3.5f * s, cy - 1.5f * s, cx - 3.5f * s, cy + 1.5f * s, th, c);
                fillCircle(cx + static_cast<int>(4 * s), cy - static_cast<int>(1.5f * s), 1.3f * s, c);
                fillCircle(cx + static_cast<int>(5.5f * s), cy + static_cast<int>(1.5f * s), 1.3f * s, c);
                break;
            }
            default:
                break;
        }
    }

    void text(const std::string& str, int x, int y, int px, RGBA c,
              const std::string& fontPath, const std::string& gravity = "NorthWest") {
        textOps.push_back({str, x, y, px, c, fontPath, gravity});
    }

    static std::string escMvg(const std::string& s) {
        std::string out;
        for (char c : s) {
            if (c == '\'' || c == '\\') out += '\\';
            out += c;
        }
        return out;
    }

    static std::string hexCol(RGBA c) {
        char buf[36];
        std::snprintf(buf, sizeof(buf), "rgba(%d,%d,%d,%.3f)", c.r, c.g, c.b, c.a / 255.0f);
        return buf;
    }

    bool flushTextToRgb() {
        if (textOps.empty()) return true;
        std::string tmpPpm = "/tmp/tvos_shot_tmp.ppm";
        std::string outPpm = "/tmp/tvos_shot_out.ppm";
        {
            std::ofstream ppm(tmpPpm, std::ios::binary);
            ppm << "P6\n" << w << " " << h << "\n255\n";
            ppm.write(reinterpret_cast<const char*>(rgb.data()), static_cast<std::streamsize>(rgb.size()));
        }

        std::vector<std::string> args = {"convert", "-density", "72", tmpPpm};
        for (const auto& op : textOps) {
            int tx = op.x;
            if (op.gravity == "North" || op.gravity == "Center") tx = op.x - w / 2;
            args.push_back("-font");
            args.push_back(op.fontPath);
            args.push_back("-pointsize");
            args.push_back(std::to_string(op.px));
            args.push_back("-fill");
            args.push_back(hexCol(op.c));
            args.push_back("-gravity");
            args.push_back(op.gravity);
            args.push_back("-draw");
            args.push_back("text " + std::to_string(tx) + "," + std::to_string(op.y) + " '" + escMvg(op.str) + "'");
        }
        args.push_back(outPpm);

        std::vector<char*> cArgs;
        cArgs.reserve(args.size() + 1);
        for (auto& a : args) cArgs.push_back(a.data());
        cArgs.push_back(nullptr);

        pid_t pid = fork();
        int status = 1;
        if (pid == 0) {
            execvp("convert", cArgs.data());
            _exit(127);
        } else if (pid > 0) {
            waitpid(pid, &status, 0);
        }
        bool ok = (WIFEXITED(status) && WEXITSTATUS(status) == 0);
        if (ok) {
            int tw = 0, th = 0, tc = 0;
            stbi_uc* img = stbi_load(outPpm.c_str(), &tw, &th, &tc, 3);
            if (img && tw == w && th == h) {
                std::copy(img, img + static_cast<size_t>(w) * h * 3, rgb.begin());
                stbi_image_free(img);
            }
        }
        fs::remove(tmpPpm);
        fs::remove(outPpm);
        textOps.clear();
        return ok;
    }

    void drawRainbowTv(int cx, int cy, int px) {
        int bw = 180, bh = 120;
        std::string maskPng = "/tmp/tvos_tv_mask.png";
        std::vector<std::string> args = {
            "convert", "-density", "72", "-size", std::to_string(bw) + "x" + std::to_string(bh),
            "xc:black", "-font", F_MED, "-pointsize", std::to_string(px),
            "-fill", "white", "-gravity", "Center", "-draw", "text 0,0 'tv'",
            maskPng
        };
        std::vector<char*> cArgs;
        for (auto& a : args) cArgs.push_back(a.data());
        cArgs.push_back(nullptr);
        pid_t pid = fork();
        int status = 1;
        if (pid == 0) { execvp("convert", cArgs.data()); _exit(127); }
        else if (pid > 0) waitpid(pid, &status, 0);

        int tw = 0, th = 0, tc = 0;
        stbi_uc* mask = stbi_load(maskPng.c_str(), &tw, &th, &tc, 1);
        fs::remove(maskPng);
        if (!mask || tw <= 0 || th <= 0) return;

        int minX = tw, maxX = 0;
        for (int y = 0; y < th; ++y) {
            for (int x = 0; x < tw; ++x) {
                if (mask[y * tw + x] > 10) {
                    minX = std::min(minX, x);
                    maxX = std::max(maxX, x);
                }
            }
        }
        if (maxX <= minX) { minX = 0; maxX = tw - 1; }
        std::vector<GradStop> rainbow = {
            {0.00f, {255, 90, 95, 255}},
            {0.25f, {255, 189, 46, 255}},
            {0.50f, {76, 217, 100, 255}},
            {0.75f, {58, 160, 255, 255}},
            {1.00f, {176, 91, 255, 255}}
        };
        int ox = cx - tw / 2, oy = cy - th / 2;
        for (int y = 0; y < th; ++y) {
            for (int x = 0; x < tw; ++x) {
                uint8_t a = mask[y * tw + x];
                if (a == 0) continue;
                float t = std::clamp(static_cast<float>(x - minX) / std::max(1, maxX - minX), 0.0f, 1.0f);
                RGBA c = sampleStops(rainbow, t);
                c.a = a;
                blendPixel(ox + x, oy + y, c);
            }
        }
        stbi_image_free(mask);
    }

    bool savePng(const std::string& outPngPath) {
        if (!flushTextToRgb()) return false;
        std::string tmpPpm = "/tmp/tvos_shot_final.ppm";
        {
            std::ofstream ppm(tmpPpm, std::ios::binary);
            ppm << "P6\n" << w << " " << h << "\n255\n";
            ppm.write(reinterpret_cast<const char*>(rgb.data()), static_cast<std::streamsize>(rgb.size()));
        }
        std::vector<std::string> args = {"convert", tmpPpm, outPngPath};
        std::vector<char*> cArgs;
        for (auto& a : args) cArgs.push_back(a.data());
        cArgs.push_back(nullptr);
        pid_t pid = fork();
        int status = 1;
        if (pid == 0) { execvp("convert", cArgs.data()); _exit(127); }
        else if (pid > 0) waitpid(pid, &status, 0);
        fs::remove(tmpPpm);
        return WIFEXITED(status) && WEXITSTATUS(status) == 0;
    }
};

void drawHomeBase(Frame& f, bool focused) {
    const float u = 1.5f; // 1920/1280 = 1.5
    f.drawDefaultWallpaper(false);

    // .gr: left:82em; top:36em; font-size:15em; letter-spacing:.3em
    f.text("G O O D   E V E N I N G", static_cast<int>(82 * u), static_cast<int>(36 * u),
           static_cast<int>(15 * u), {243, 245, 255, 220}, F_REG);

    // .ck: left:76em; top:62em; b:76em
    f.text("9:42", static_cast<int>(76 * u), static_cast<int>(62 * u),
           static_cast<int>(76 * u), {255, 255, 255, 255}, F_LIGHT);
    f.text("P M", static_cast<int>(268 * u), static_cast<int>(110 * u),
           static_cast<int>(22 * u), {243, 245, 255, 245}, F_REG);
    f.fillRect(static_cast<int>(316 * u), static_cast<int>(94 * u), 2, static_cast<int>(36 * u), {255, 255, 255, 130});
    f.text("S A T U R D A Y ,   2 8   N O V E M B E R", static_cast<int>(338 * u), static_cast<int>(114 * u),
           static_cast<int>(17 * u), {243, 245, 255, 210}, F_REG);

    // .tr: right:75em; top:78em; 3 .ib circles 53em
    int ibSize = static_cast<int>(53 * u);
    int ibGap = static_cast<int>(23 * u);
    int trRight = static_cast<int>(75 * u);
    int trTop = static_cast<int>(78 * u);
    for (int i = 0; i < 3; ++i) {
        int bx = 1920 - trRight - (3 - i) * ibSize - (2 - i) * ibGap;
        int cx = bx + ibSize / 2;
        int cy = trTop + ibSize / 2;
        f.fillCircle(cx, cy, ibSize * 0.5f, {20, 24, 22, 115});
        f.strokeCircle(cx, cy, ibSize * 0.5f, 2.2f, {255, 255, 255, 76});
        if (i == 0) f.drawIconUsbStorage(cx, cy, static_cast<int>(26 * u), {243, 245, 255, 255});
        else if (i == 1) f.drawIconWifi(cx, cy, static_cast<int>(26 * u), {243, 245, 255, 255});
        else f.drawIconSettingsDashed(cx, cy, static_cast<int>(26 * u), {243, 245, 255, 255});
    }

    // .cap: right:76em; top:148em
    f.text("Matchday Showdown", static_cast<int>(76 * u), static_cast<int>(148 * u),
           static_cast<int>(17 * u), {243, 245, 255, 235}, F_REG, "NorthEast");

    // #hn: left:93em; bottom:233em; font-size:58em; font-weight:300
    f.text("YouTube", static_cast<int>(93 * u), 1080 - static_cast<int>(304 * u),
           static_cast<int>(58 * u), {255, 255, 255, static_cast<uint8_t>(focused ? 255 : 110)}, F_LIGHT);

    // .dk: left:76em; right:77em; bottom:28em; height:164em; border-radius:48em
    int dkX = static_cast<int>(76 * u), dkW = 1920 - static_cast<int>((76 + 77) * u);
    int dkH = static_cast<int>(164 * u), dkY = 1080 - static_cast<int>(28 * u) - dkH;
    f.fillRoundedRect(dkX, dkY, dkW, dkH, static_cast<int>(48 * u), {255, 255, 255, 14});
    f.strokeRoundedRect(dkX, dkY, dkW, dkH, static_cast<int>(48 * u), 3, {255, 255, 255, 64});

    // Exact dock tiles: YouTube, Netflix, Prime Video, JioHotstar, Apple TV
    int cardW = static_cast<int>(186 * u), cardH = static_cast<int>(104 * u);
    int cardGap = static_cast<int>(35 * u), cardRad = static_cast<int>(15 * u);
    int baseX = dkX + static_cast<int>(20 * u);
    int baseY = dkY + (dkH - cardH) / 2;

    for (int i = 0; i < 5; ++i) {
        int cx = baseX + i * (cardW + cardGap);
        bool fTile = (focused && i == 0);
        float sc = fTile ? 1.10f : 1.0f;
        int dw = static_cast<int>(std::round(cardW * sc)), dh = static_cast<int>(std::round(cardH * sc));
        int dx = cx - (dw - cardW) / 2, dy = baseY - (dh - cardH) / 2;
        int dr = static_cast<int>(std::round(cardRad * sc));

        if (fTile) {
            f.fillRoundedRect(dx - 8, dy - 8, dw + 16, dh + 16, dr + 8, {255, 255, 255, 11});
            f.fillRoundedRect(dx - 5, dy - 5, dw + 10, dh + 10, dr + 5, {255, 255, 255, 20});
            f.fillRoundedRect(dx - 2, dy - 2, dw + 4, dh + 4, dr + 2, {255, 255, 255, 34});
        }
        if (i == 0 || i == 1) {
            f.fillRoundedRect(dx, dy, dw, dh, dr, {255, 255, 255, 255});
        } else if (i == 2) {
            f.fillGradientRoundedRect(dx, dy, dw, dh, dr, {{0.0f, {26, 140, 255, 255}}, {1.0f, {10, 104, 240, 255}}}, 135.0f);
        } else if (i == 3) {
            f.fillGradientRoundedRect(dx, dy, dw, dh, dr,
                {{0.0f, {0, 180, 255, 255}}, {0.55f, {123, 63, 242, 255}}, {1.0f, {255, 10, 120, 255}}}, 110.0f);
        } else {
            f.fillGradientRoundedRect(dx, dy, dw, dh, dr, {{0.0f, {42, 42, 44, 255}}, {1.0f, {20, 20, 22, 255}}}, 160.0f);
        }
        if (fTile) {
            f.strokeRoundedRect(dx, dy, dw, dh, dr, 2, {255, 255, 255, 215});
        }

        int midX = dx + dw / 2, midY = dy + dh / 2;
        if (i == 0) {
            f.drawIconYouTube(dx + static_cast<int>(38 * u * sc), midY, static_cast<int>(32 * u * sc));
            f.text("YouTube", dx + static_cast<int>(60 * u * sc), dy + static_cast<int>(33 * u * sc),
                   static_cast<int>(26 * u * sc), {15, 15, 15, 255}, F_SEMI);
        } else if (i == 1) {
            f.text("NETFLIX", midX, dy + static_cast<int>(21 * u), static_cast<int>(54 * u), {229, 9, 20, 255}, F_BEBAS, "North");
        } else if (i == 2) {
            f.text("prime video", midX, dy + static_cast<int>(24 * u), static_cast<int>(27 * u), {255, 255, 255, 255}, F_SEMI, "North");
            f.drawPrimeSmile(midX, midY + static_cast<int>(16 * u), static_cast<int>(66 * u), {255, 255, 255, 255});
        } else if (i == 3) {
            f.drawFourPointStar(dx + static_cast<int>(26 * u), midY, static_cast<int>(13 * u), {255, 255, 255, 255});
            f.text("JioHotstar", dx + static_cast<int>(44 * u), dy + static_cast<int>(33 * u),
                   static_cast<int>(25 * u), {255, 255, 255, 255}, F_SEMI);
        } else {
            f.drawRainbowTv(midX, midY, static_cast<int>(60 * u));
        }
    }
    f.flushTextToRgb();
}

void shot01HomeAppsBar(const std::string& dir) {
    Frame f;
    drawHomeBase(f, true);
    f.savePng(dir + "/01_home_apps_bar.png");
}

void drawSettingsShell(Frame& f, int activeCat, const std::string& title) {
    f.drawDefaultWallpaper(true);
    const float r = 24.0f; // clamp(13, 0.013*1920=24.96, 24) = 24px
    RGBA ac{124, 140, 255, 255};
    RGBA glassBg{255, 255, 255, 19};
    RGBA glassLine{255, 255, 255, 41};
    RGBA muted{154, 164, 200, 255};
    RGBA txt{243, 245, 255, 255};

    int padX = static_cast<int>(2.0f * r), padTop = static_cast<int>(1.6f * r), padBot = static_cast<int>(4.0f * r);
    int sideW = static_cast<int>(19.0f * r), gap = static_cast<int>(1.4f * r);
    int panelH = 1080 - padTop - padBot, rad = static_cast<int>(1.6f * r);

    f.fillGlassCard(padX, padTop, sideW, panelH, rad, glassBg, glassLine, false, ac);
    int logoCx = padX + static_cast<int>(2.65f * r), logoCy = padTop + static_cast<int>(2.45f * r);
    f.drawConicRing(logoCx, logoCy, static_cast<int>(0.95f * r), 0, ac);
    f.text("TV OS", padX + static_cast<int>(4.3f * r), logoCy - static_cast<int>(0.65f * r),
           static_cast<int>(1.25f * r), txt, F_SEMI);

    struct Cat { const char* name; tvos::SettingIcon ic; };
    const Cat cats[] = {
        {"Network", tvos::SettingIcon::Network}, {"Display", tvos::SettingIcon::Display},
        {"Wallpaper", tvos::SettingIcon::Wallpaper}, {"Picture", tvos::SettingIcon::Picture},
        {"Sound", tvos::SettingIcon::Sound}, {"Apps", tvos::SettingIcon::Apps},
        {"Storage", tvos::SettingIcon::Storage}, {"Accessibility", tvos::SettingIcon::Accessibility},
        {"Privacy", tvos::SettingIcon::Privacy}, {"System", tvos::SettingIcon::System},
        {"About", tvos::SettingIcon::About}
    };
    int navX = padX + static_cast<int>(0.9f * r), navW = sideW - static_cast<int>(1.8f * r);
    int navY0 = padTop + static_cast<int>(4.6f * r), navH = static_cast<int>(2.95f * r), navGap = static_cast<int>(0.30f * r);

    for (int i = 0; i < 11; ++i) {
        int ny = navY0 + i * (navH + navGap);
        bool active = (i == activeCat);
        if (active) {
            f.fillGlassCard(navX, ny, navW, navH, static_cast<int>(1.0f * r), {255, 255, 255, 33}, {0, 0, 0, 0}, false, ac, 0, 2);
            f.fillRect(navX + 1, ny + static_cast<int>(0.55f * r), 3, navH - static_cast<int>(1.1f * r), ac);
        }
        RGBA icCol = active ? txt : muted;
        int iconCx = navX + static_cast<int>(1.75f * r);
        int iconCy = ny + navH / 2;
        f.drawSettingIcon(cats[i].ic, iconCx, iconCy, static_cast<int>(1.25f * r), icCol);
        f.text(cats[i].name, navX + static_cast<int>(3.4f * r), iconCy - static_cast<int>(0.52f * r),
               static_cast<int>(1.05f * r), icCol, active ? F_SEMI : F_REG);
    }

    int mainX = padX + sideW + gap, mainW = 1920 - mainX - padX;
    f.fillGlassCard(mainX, padTop, mainW, panelH, rad, glassBg, glassLine, false, ac);
    f.text(title, mainX + static_cast<int>(1.8f * r), padTop + static_cast<int>(1.25f * r),
           static_cast<int>(2.1f * r), txt, F_SEMI);
    f.text("9:42 PM", padX + static_cast<int>(1.8f * r), padTop + static_cast<int>(1.75f * r),
           static_cast<int>(1.2f * r), muted, F_REG, "NorthEast");
    f.text("Arrow keys to move · Enter to select · Esc to go back · or just tap",
           1920 / 2, 1080 - static_cast<int>(1.9f * r), static_cast<int>(0.85f * r), muted, F_REG, "North");
}

void shot02SettingsWallpaper(const std::string& dir) {
    Frame f;
    drawSettingsShell(f, 2, "Wallpaper");
    const float r = 24.0f;
    RGBA ac{124, 140, 255, 255}, txt{243, 245, 255, 255}, muted{154, 164, 200, 255};

    int listX = 48 + static_cast<int>(19 * r + 1.4f * r + 2.2f * r);
    int mainW = 1920 - (48 + static_cast<int>(19 * r + 1.4f * r)) - 48;
    int listW = mainW - static_cast<int>(4.4f * r);
    int listY = static_cast<int>(1.6f * r + 4.8f * r);
    int rowH = static_cast<int>(4.15f * r), rowGap = static_cast<int>(0.6f * r);

    struct Row { std::string lbl, desc, val; bool foc, act, ic; };
    std::vector<Row> rows = {
        {"Scan local wallpapers", "Refresh images from ~/Pictures & /usr/share/backgrounds", "›", false, false, false},
        {"Browse Files for wallpaper", "Select any PNG or JPG photo as TV OS wallpaper", "›", false, false, false},
        {"Original TV OS (Matchday Showdown)", "Default TV OS HTML wallpaper", "✓ Active", true, true, true},
        {"Emerald Aurora", "Animated aurora theme", "Apply", false, false, true},
        {"Midnight Indigo", "Animated aurora theme", "Apply", false, false, true},
        {"Crimson Nebula", "Animated aurora theme", "Apply", false, false, true},
        {"debian-ceratopsian-16x9.png", "/usr/share/backgrounds/debian-13/ceratopsian.png", "Apply", false, false, true}
    };

    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
        int ry = listY + i * (rowH + rowGap);
        f.fillGlassCard(listX, ry, listW, rowH, static_cast<int>(1.1f * r),
                        rows[i].foc ? RGBA{255, 255, 255, 43} : RGBA{255, 255, 255, 15},
                        {255, 255, 255, 18}, rows[i].foc, ac, 1, 2);
        int txX = listX + static_cast<int>(1.3f * r);
        if (rows[i].ic) {
            f.drawSettingIcon(tvos::SettingIcon::Wallpaper, txX + static_cast<int>(1.0f * r), ry + rowH / 2, static_cast<int>(1.4f * r), txt);
            txX += static_cast<int>(2.9f * r);
        }
        f.text(rows[i].lbl, txX, ry + static_cast<int>(0.9f * r), static_cast<int>(1.1f * r), txt, F_SEMI);
        f.text(rows[i].desc, txX, ry + static_cast<int>(2.4f * r), static_cast<int>(0.85f * r), muted, F_REG);
        int rightFromEdge = 1920 - (listX + listW - static_cast<int>(1.3f * r));
        f.text(rows[i].val, rightFromEdge, ry + static_cast<int>(1.55f * r), static_cast<int>(0.95f * r),
               rows[i].act ? RGBA{53, 224, 192, 255} : muted, rows[i].act ? F_SEMI : F_REG, "NorthEast");
    }
    f.savePng(dir + "/02_settings_wallpaper.png");
}

void shot03SettingsSystemClose(const std::string& dir) {
    Frame f;
    drawSettingsShell(f, 9, "System");
    const float r = 24.0f;
    RGBA ac{124, 140, 255, 255}, txt{243, 245, 255, 255}, muted{154, 164, 200, 255}, red{255, 122, 138, 255};

    int listX = 48 + static_cast<int>(19 * r + 1.4f * r + 2.2f * r);
    int mainW = 1920 - (48 + static_cast<int>(19 * r + 1.4f * r)) - 48;
    int listW = mainW - static_cast<int>(4.4f * r);
    int listY = static_cast<int>(1.6f * r + 4.8f * r);
    int rowH = static_cast<int>(4.15f * r), rowGap = static_cast<int>(0.6f * r);

    struct Row { std::string lbl, desc, val; bool danger, foc; };
    std::vector<Row> rows = {
        {"Language", "", "‹  English  ›", false, false},
        {"Time zone", "", "‹  Dhaka (GMT+6)  ›", false, false},
        {"Clock format", "", "‹  12-hour  ›", false, false},
        {"HDMI CEC", "Control TV and receiver with one remote", "ON", false, false},
        {"Reload OS apps", "Rescan Debian .desktop, Windows & Terminal apps", "›", false, false},
        {"Reset all settings", "Restore defaults and clear saved networks", "›", true, false},
        {"Close app", "Exit TV OS fullscreen launcher and return to desktop", "›", true, true}
    };

    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
        int ry = listY + i * (rowH + rowGap);
        f.fillGlassCard(listX, ry, listW, rowH, static_cast<int>(1.1f * r),
                        rows[i].foc ? RGBA{255, 255, 255, 43} : RGBA{255, 255, 255, 15},
                        {255, 255, 255, 18}, rows[i].foc, ac, 1, 2);
        int txX = listX + static_cast<int>(1.3f * r);
        if (rows[i].desc.empty()) {
            f.text(rows[i].lbl, txX, ry + static_cast<int>(1.45f * r), static_cast<int>(1.1f * r), txt, F_SEMI);
        } else {
            f.text(rows[i].lbl, txX, ry + static_cast<int>(0.9f * r), static_cast<int>(1.1f * r), rows[i].danger ? red : txt, F_SEMI);
            f.text(rows[i].desc, txX, ry + static_cast<int>(2.4f * r), static_cast<int>(0.85f * r), muted, F_REG);
        }
        int rightFromEdge = 1920 - (listX + listW - static_cast<int>(1.3f * r));
        f.text(rows[i].val, rightFromEdge, ry + static_cast<int>(1.45f * r), static_cast<int>(1.0f * r),
               rows[i].danger ? red : muted, F_REG, "NorthEast");
    }

    // Flush underlying Settings text BEFORE drawing #modal backdrop & glass dialog
    f.flushTextToRgb();

    // #modal overlay
    f.fillRect(0, 0, 1920, 1080, {3, 5, 12, 165});
    int mw = static_cast<int>(26.0f * r), mh = static_cast<int>(11.0f * r);
    int mx = (1920 - mw) / 2, my = (1080 - mh) / 2;
    f.fillGlassCard(mx, my, mw, mh, static_cast<int>(1.6f * r), {18, 22, 38, 245}, {255, 255, 255, 50}, false, ac);
    f.text("Close TV OS fullscreen launcher?", 1920 / 2, my + static_cast<int>(2.5f * r),
           static_cast<int>(1.15f * r), txt, F_REG, "North");
    int btnW = static_cast<int>(8.5f * r), btnH = static_cast<int>(2.8f * r), btnY = my + mh - static_cast<int>(4.5f * r);
    int cX = mx + mw / 2 - btnW - static_cast<int>(0.5f * r), kX = mx + mw / 2 + static_cast<int>(0.5f * r);
    f.fillGlassCard(cX, btnY, btnW, btnH, static_cast<int>(1.0f * r), {255, 255, 255, 26}, {255, 255, 255, 41}, false, ac);
    f.text("Cancel", cX + btnW / 2, btnY + static_cast<int>(0.85f * r), static_cast<int>(1.0f * r), txt, F_REG, "North");
    f.fillGlassCard(kX, btnY, btnW, btnH, static_cast<int>(1.0f * r), {255, 255, 255, 51}, {255, 255, 255, 41}, true, ac);
    f.text("Close app", kX + btnW / 2, btnY + static_cast<int>(0.85f * r), static_cast<int>(1.0f * r), txt, F_REG, "North");

    f.savePng(dir + "/03_settings_system_close.png");
}

void shot04LinuxAptStore(const std::string& dir) {
    Frame f;
    drawHomeBase(f, false);
    const float r = 24.0f;
    RGBA ac{124, 140, 255, 255}, txt{243, 245, 255, 255}, muted{154, 164, 200, 255};

    f.fillRect(0, 0, 1920, 1080, {3, 5, 12, 150});
    int winX = static_cast<int>(4.0f * r), winY = static_cast<int>(2.6f * r);
    int winW = 1920 - winX * 2, winH = 1080 - winY * 2;
    f.fillGlassCard(winX, winY, winW, winH, static_cast<int>(1.6f * r), {18, 22, 36, 220}, {255, 255, 255, 41}, false, ac);

    int innerX = winX + static_cast<int>(1.6f * r), innerW = winW - static_cast<int>(3.2f * r);
    int hdrY = winY + static_cast<int>(2.2f * r);
    f.text("Store", innerX, hdrY - static_cast<int>(0.9f * r), static_cast<int>(1.7f * r), txt, F_SEMI);

    int wxW = static_cast<int>(7.8f * r), wxH = static_cast<int>(2.2f * r), wxX = innerX + innerW - wxW;
    f.fillGlassCard(wxX, hdrY - wxH / 2, wxW, wxH, static_cast<int>(1.0f * r), {255, 255, 255, 26}, {255, 255, 255, 41}, false, ac);
    f.text("Close · Esc", wxX + wxW / 2, hdrY - static_cast<int>(0.5f * r), static_cast<int>(0.95f * r), txt, F_REG, "North");

    int sbW = static_cast<int>(18.0f * r), sbX = wxX - sbW - static_cast<int>(1.0f * r);
    f.fillGlassCard(sbX, hdrY - wxH / 2, sbW, wxH, static_cast<int>(0.9f * r), {255, 255, 255, 18}, {255, 255, 255, 36}, false, ac);
    f.text("Search Store / APT (/ key)…", sbX + static_cast<int>(0.8f * r), hdrY - static_cast<int>(0.45f * r), static_cast<int>(0.9f * r), muted, F_REG);

    struct StoreItem { const char* name; tvos::SettingIcon ic; bool inst; bool foc; };
    const StoreItem items[12] = {
        {"Spotify", tvos::SettingIcon::Sound, false, false},
        {"Disney+", tvos::SettingIcon::Display, false, true},
        {"Twitch", tvos::SettingIcon::Gamepad, false, false},
        {"Plex", tvos::SettingIcon::Display, true, false},
        {"VLC", tvos::SettingIcon::Picture, true, false},
        {"Kodi", tvos::SettingIcon::Apps, false, false},
        {"Weather", tvos::SettingIcon::Display, false, false},
        {"Calendar", tvos::SettingIcon::System, false, false},
        {"Photos", tvos::SettingIcon::Wallpaper, true, false},
        {"Games Hub", tvos::SettingIcon::Gamepad, false, false},
        {"Fitness", tvos::SettingIcon::Accessibility, false, false},
        {"News", tvos::SettingIcon::About, false, false}
    };

    int gridY = winY + static_cast<int>(4.5f * r);
    int cols = 4, gap = static_cast<int>(1.0f * r);
    int cardW = (innerW - gap * (cols - 1)) / cols, cardH = static_cast<int>(4.8f * r);
    for (int i = 0; i < 12; ++i) {
        int row = i / cols, col = i % cols;
        int cx = innerX + col * (cardW + gap), cy = gridY + row * (cardH + gap);
        f.fillGlassCard(cx, cy, cardW, cardH, static_cast<int>(1.1f * r),
                        items[i].foc ? RGBA{255, 255, 255, 43} : RGBA{255, 255, 255, 18},
                        {255, 255, 255, 20}, items[i].foc, ac, 1, 2);
        f.drawSettingIcon(items[i].ic, cx + static_cast<int>(1.8f * r), cy + cardH / 2, static_cast<int>(1.5f * r), txt);
        int txtX = cx + static_cast<int>(3.4f * r);
        f.text(items[i].name, txtX, cy + static_cast<int>(1.05f * r), static_cast<int>(1.05f * r), txt, F_SEMI);
        f.text("Free · 24 MB", txtX, cy + static_cast<int>(2.60f * r), static_cast<int>(0.82f * r), muted, F_REG);

        int pw = static_cast<int>(5.2f * r), ph = static_cast<int>(1.9f * r);
        int px = cx + cardW - static_cast<int>(1.0f * r) - pw, py = cy + (cardH - ph) / 2;
        f.fillRoundedRect(px, py, pw, ph, static_cast<int>(0.8f * r), items[i].inst ? RGBA{255, 255, 255, 36} : ac);
        f.text(items[i].inst ? "Installed" : "Install", px + pw / 2, py + static_cast<int>(0.45f * r),
               static_cast<int>(0.9f * r), items[i].inst ? txt : RGBA{6, 16, 31, 255}, F_SEMI, "North");
    }

    f.savePng(dir + "/04_linux_apt_store.png");
}

void shot05TerminalAddApp(const std::string& dir) {
    Frame f;
    drawHomeBase(f, false);
    const float r = 24.0f;
    RGBA ac{124, 140, 255, 255}, txt{243, 245, 255, 255};

    f.fillRect(0, 0, 1920, 1080, {3, 5, 12, 150});
    int winX = static_cast<int>(4.0f * r), winY = static_cast<int>(2.6f * r);
    int winW = 1920 - winX * 2, winH = 1080 - winY * 2;
    f.fillGlassCard(winX, winY, winW, winH, static_cast<int>(1.6f * r), {18, 22, 36, 225}, {255, 255, 255, 41}, false, ac);

    int innerX = winX + static_cast<int>(1.6f * r), innerW = winW - static_cast<int>(3.2f * r);
    int hdrY = winY + static_cast<int>(2.2f * r);
    f.text("Terminal", innerX, hdrY - static_cast<int>(0.9f * r), static_cast<int>(1.7f * r), txt, F_SEMI);

    int wxW = static_cast<int>(7.8f * r), wxH = static_cast<int>(2.2f * r), wxX = innerX + innerW - wxW;
    f.fillGlassCard(wxX, hdrY - wxH / 2, wxW, wxH, static_cast<int>(1.0f * r), {255, 255, 255, 26}, {255, 255, 255, 41}, false, ac);
    f.text("Close · Esc", wxX + wxW / 2, hdrY - static_cast<int>(0.5f * r), static_cast<int>(0.95f * r), txt, F_REG, "North");

    int tmX = innerX, tmY = winY + static_cast<int>(4.2f * r);
    int tmW = innerW, tmH = winH - static_cast<int>(5.4f * r);
    f.fillRoundedRect(tmX, tmY, tmW, tmH, static_cast<int>(1.0f * r), {0, 0, 0, 145});

    struct TLine { std::string s; bool prompt; };
    std::vector<TLine> lines = {
        {"TV OS 4.2.1 Terminal. Type help to see commands.", false},
        {"OS Integration: run `addapp \"Name\" \"cmd\"`, `install <pkg>`, or any Linux/Windows command.", false},
        {"tv@tvos:~$ cat /etc/os-release | head -n 2", true},
        {"PRETTY_NAME=\"Debian GNU/Linux 13 (trixie)\"", false},
        {"VERSION_ID=\"13\"", false},
        {"tv@tvos:~$ addapp \"RetroArch Gaming\" \"retroarch\"", true},
        {"Added 'RetroArch Gaming' -> Home Apps Bar!", false},
        {"tv@tvos:~$ install htop", true},
        {"Installing 'htop' via OS package manager...", false},
        {"Success! 'htop' is now in your Home Apps Bar.", false},
        {"tv@tvos:~$ addapp \"GIMP Studio\" \"gimp\"_", true}
    };

    int padIn = static_cast<int>(1.2f * r), fontPx = static_cast<int>(0.95f * r), lineH = static_cast<int>(fontPx * 1.55f);
    for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
        f.text(lines[i].s, tmX + padIn, tmY + padIn + i * lineH, fontPx,
               lines[i].prompt ? RGBA{76, 255, 154, 255} : RGBA{214, 255, 230, 255}, F_MONO);
    }

    f.savePng(dir + "/05_terminal_add_app.png");
}

} // namespace

int main() {
    std::string outDir = "test_screenshots";
    std::string pubDir = "public/test_screenshots";
    fs::create_directories(outDir);
    fs::create_directories(pubDir);

    std::cout << "Generating 1920x1080 1:1 HTML-parity TVosSapp test screenshots...\n";
    shot01HomeAppsBar(outDir);
    shot02SettingsWallpaper(outDir);
    shot03SettingsSystemClose(outDir);
    shot04LinuxAptStore(outDir);
    shot05TerminalAddApp(outDir);

    for (const auto& entry : fs::directory_iterator(outDir)) {
        if (entry.path().extension() == ".png") {
            fs::copy_file(entry.path(), fs::path(pubDir) / entry.path().filename(),
                          fs::copy_options::overwrite_existing);
            std::cout << "  Generated: " << entry.path().string() << "\n";
        }
    }
    return 0;
}
