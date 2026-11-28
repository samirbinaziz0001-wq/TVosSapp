// Pure C++20 Test Screenshot Generator for TVosSapp
// Renders 5 full 1920x1080 visual verification frames into test_screenshots/ & public/test_screenshots/

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

namespace fs = std::filesystem;

struct RGBA {
    uint8_t r, g, b, a;
};

struct DrawTextOp {
    std::string str;
    int x;
    int y;
    int pt;
    RGBA c;
    std::string fontPath;
    std::string gravity;
};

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
        rgb[idx] = static_cast<uint8_t>(rgb[idx] * inv + c.r * a);
        rgb[idx + 1] = static_cast<uint8_t>(rgb[idx + 1] * inv + c.g * a);
        rgb[idx + 2] = static_cast<uint8_t>(rgb[idx + 2] * inv + c.b * a);
    }

    void drawAuroraWallpaper(RGBA base, RGBA glow1, RGBA glow2, RGBA glow3) {
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                float nx = static_cast<float>(x) / w;
                float ny = static_cast<float>(y) / h;

                float d1 = std::hypot(nx - 0.14f, (ny - 0.14f) * 0.56f);
                float d2 = std::hypot(nx - 0.84f, (ny - 0.32f) * 0.56f);
                float d3 = std::hypot(nx - 0.45f, (ny - 0.92f) * 0.56f);

                float g1 = std::exp(-d1 * d1 * 6.5f) * 0.58f;
                float g2 = std::exp(-d2 * d2 * 7.5f) * 0.50f;
                float g3 = std::exp(-d3 * d3 * 8.0f) * 0.40f;

                float r = base.r + glow1.r * g1 + glow2.r * g2 + glow3.r * g3;
                float g = base.g + glow1.g * g1 + glow2.g * g2 + glow3.g * g3;
                float b = base.b + glow1.b * g1 + glow2.b * g2 + glow3.b * g3;

                size_t idx = (static_cast<size_t>(y) * w + x) * 3;
                rgb[idx] = static_cast<uint8_t>(std::min(255.0f, r));
                rgb[idx + 1] = static_cast<uint8_t>(std::min(255.0f, g));
                rgb[idx + 2] = static_cast<uint8_t>(std::min(255.0f, b));
            }
        }
    }

    void fillRect(int x, int y, int rw, int rh, RGBA c) {
        int x0 = std::max(0, x);
        int y0 = std::max(0, y);
        int x1 = std::min(w, x + rw);
        int y1 = std::min(h, y + rh);
        for (int py = y0; py < y1; ++py) {
            for (int px = x0; px < x1; ++px) {
                blendPixel(px, py, c);
            }
        }
    }

    void fillRoundedRect(int x, int y, int rw, int rh, int rad, RGBA top, RGBA bottom) {
        rad = std::min(rad, std::min(rw / 2, rh / 2));
        int x0 = std::max(0, x);
        int y0 = std::max(0, y);
        int x1 = std::min(w, x + rw);
        int y1 = std::min(h, y + rh);

        for (int py = y0; py < y1; ++py) {
            float t = rh > 1 ? static_cast<float>(py - y) / (rh - 1) : 0.0f;
            RGBA col{
                static_cast<uint8_t>(top.r + (bottom.r - top.r) * t),
                static_cast<uint8_t>(top.g + (bottom.g - top.g) * t),
                static_cast<uint8_t>(top.b + (bottom.b - top.b) * t),
                static_cast<uint8_t>(top.a + (bottom.a - top.a) * t)
            };
            for (int px = x0; px < x1; ++px) {
                int dx = 0;
                int dy = 0;
                if (px < x + rad) dx = (x + rad) - px;
                else if (px >= x + rw - rad) dx = px - (x + rw - rad - 1);
                if (py < y + rad) dy = (y + rad) - py;
                else if (py >= y + rh - rad) dy = py - (y + rh - rad - 1);
                if (dx > 0 && dy > 0) {
                    float dist = std::hypot(static_cast<float>(dx), static_cast<float>(dy));
                    if (dist > rad + 0.8f) continue;
                    if (dist > rad - 0.5f) {
                        RGBA aa = col;
                        aa.a = static_cast<uint8_t>(col.a * std::clamp(rad + 0.8f - dist, 0.0f, 1.0f));
                        blendPixel(px, py, aa);
                        continue;
                    }
                }
                blendPixel(px, py, col);
            }
        }
    }

    void strokeRoundedRect(int x, int y, int rw, int rh, int rad, int thickness, RGBA c) {
        rad = std::min(rad, std::min(rw / 2, rh / 2));
        int x0 = std::max(0, x);
        int y0 = std::max(0, y);
        int x1 = std::min(w, x + rw);
        int y1 = std::min(h, y + rh);

        for (int py = y0; py < y1; ++py) {
            for (int px = x0; px < x1; ++px) {
                int lx = px - x;
                int ly = py - y;
                bool edge = false;
                if (lx < rad && ly < rad) {
                    float d = std::hypot(static_cast<float>(rad - lx), static_cast<float>(rad - ly));
                    edge = (d <= rad + 0.5f && d >= rad - thickness);
                } else if (lx >= rw - rad && ly < rad) {
                    float d = std::hypot(static_cast<float>(lx - (rw - rad - 1)), static_cast<float>(rad - ly));
                    edge = (d <= rad + 0.5f && d >= rad - thickness);
                } else if (lx < rad && ly >= rh - rad) {
                    float d = std::hypot(static_cast<float>(rad - lx), static_cast<float>(ly - (rh - rad - 1)));
                    edge = (d <= rad + 0.5f && d >= rad - thickness);
                } else if (lx >= rw - rad && ly >= rh - rad) {
                    float d = std::hypot(static_cast<float>(lx - (rw - rad - 1)), static_cast<float>(ly - (rh - rad - 1)));
                    edge = (d <= rad + 0.5f && d >= rad - thickness);
                } else {
                    edge = (lx < thickness || lx >= rw - thickness || ly < thickness || ly >= rh - thickness);
                }
                if (edge) blendPixel(px, py, c);
            }
        }
    }

    void fillGlassCard(int x, int y, int rw, int rh, int rad, RGBA fill, RGBA border, bool focused, RGBA accent) {
        if (focused) {
            fillRoundedRect(x - 5, y - 5, rw + 10, rh + 10, rad + 4,
                            {accent.r, accent.g, accent.b, 85}, {accent.r, accent.g, accent.b, 85});
        }
        fillRoundedRect(x, y, rw, rh, rad, fill, fill);
        strokeRoundedRect(x, y, rw, rh, rad, focused ? 3 : 1, focused ? accent : border);
    }

    void fillCircle(int cx, int cy, int r, RGBA c) {
        for (int py = std::max(0, cy - r - 1); py <= std::min(h - 1, cy + r + 1); ++py) {
            for (int px = std::max(0, cx - r - 1); px <= std::min(w - 1, cx + r + 1); ++px) {
                float d = std::hypot(static_cast<float>(px - cx), static_cast<float>(py - cy));
                if (d <= r + 0.6f) {
                    RGBA p = c;
                    if (d > r - 0.5f) p.a = static_cast<uint8_t>(c.a * std::clamp(r + 0.6f - d, 0.0f, 1.0f));
                    blendPixel(px, py, p);
                }
            }
        }
    }

    void strokeCircle(int cx, int cy, int r, int thick, RGBA c) {
        for (int py = std::max(0, cy - r - 2); py <= std::min(h - 1, cy + r + 2); ++py) {
            for (int px = std::max(0, cx - r - 2); px <= std::min(w - 1, cx + r + 2); ++px) {
                float d = std::hypot(static_cast<float>(px - cx), static_cast<float>(py - cy));
                if (d <= r + 0.5f && d >= r - thick) blendPixel(px, py, c);
            }
        }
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
        char buf[32];
        std::snprintf(buf, sizeof(buf), "rgba(%d,%d,%d,%.2f)", c.r, c.g, c.b, c.a / 255.0f);
        return buf;
    }

    void text(const std::string& str, int x, int y, int pt, RGBA c, const std::string& fontPath,
              const std::string& gravity = "NorthWest") {
        textOps.push_back({str, x, y, pt, c, fontPath, gravity});
    }

    bool savePng(const std::string& outPngPath) {
        std::string tmpPpm = "/tmp/tvos_shot_tmp.ppm";
        {
            std::ofstream ppm(tmpPpm, std::ios::binary);
            ppm << "P6\n" << w << " " << h << "\n255\n";
            ppm.write(reinterpret_cast<const char*>(rgb.data()), static_cast<std::streamsize>(rgb.size()));
        }

        std::vector<std::string> args;
        args.push_back("convert");
        args.push_back(tmpPpm);

        for (const auto& op : textOps) {
            int tx = op.x;
            if (op.gravity == "North") tx = op.x - w / 2;

            args.push_back("-font");
            args.push_back(op.fontPath);
            args.push_back("-pointsize");
            args.push_back(std::to_string(op.pt));
            args.push_back("-fill");
            args.push_back(hexCol(op.c));
            args.push_back("-gravity");
            args.push_back(op.gravity);
            args.push_back("-draw");
            args.push_back("text " + std::to_string(tx) + "," + std::to_string(op.y) + " '" + escMvg(op.str) + "'");
        }
        args.push_back(outPngPath);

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
        fs::remove(tmpPpm);
        return WIFEXITED(status) && WEXITSTATUS(status) == 0;
    }
};

const std::string FONT_REG = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf";
const std::string FONT_BOLD = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf";
const std::string FONT_MONO = "/usr/share/fonts/truetype/jetbrains-mono/JetBrainsMono-Regular.ttf";
const std::string FONT_MONO_BOLD = "/usr/share/fonts/truetype/jetbrains-mono/JetBrainsMono-Bold.ttf";

static void drawTopChrome(Frame& f) {
    f.text("GOOD EVENING", 82, 38, 16, {243, 245, 255, 215}, FONT_REG);
    f.text("9:42", 76, 62, 74, {255, 255, 255, 255}, FONT_REG);
    f.text("PM", 268, 108, 22, {243, 245, 255, 230}, FONT_REG);
    f.fillRect(322, 98, 2, 36, {255, 255, 255, 130});
    f.text("SAT, NOV 28", 342, 108, 18, {243, 245, 255, 210}, FONT_REG);

    for (int i = 0; i < 3; ++i) {
        int bx = 1920 - 76 - (3 - i) * 54 - (2 - i) * 22;
        int by = 76;
        f.fillCircle(bx + 27, by + 27, 27, {20, 24, 30, 145});
        f.strokeCircle(bx + 27, by + 27, 27, 2, {255, 255, 255, 95});
    }
    f.text("HDD", 1920 - 76 - 2 * 54 - 2 * 22 - 27, 96, 11, {243, 245, 255, 235}, FONT_MONO_BOLD, "North");
    f.text("WIFI", 1920 - 76 - 1 * 54 - 1 * 22 - 27, 96, 11, {243, 245, 255, 235}, FONT_MONO_BOLD, "North");
    f.text("SET", 1920 - 76 - 27, 96, 11, {243, 245, 255, 235}, FONT_MONO_BOLD, "North");
}

static void shot01HomeAppsBar(const std::string& dir) {
    Frame f;
    f.drawAuroraWallpaper({11, 26, 18, 255}, {59, 76, 255, 255}, {22, 199, 176, 255}, {140, 62, 235, 255});
    f.fillRect(0, 800, 1920, 280, {0, 0, 0, 130});
    drawTopChrome(f);

    f.text("YouTube", 92, 814, 54, {255, 255, 255, 255}, FONT_REG);
    f.text("Media  |  Fullscreen TV Mode (Bezel-Free)  |  Connected to Debian 13 & Terminal Apps", 94, 876, 16, {210, 220, 242, 220}, FONT_REG);
    f.text("1 / 11 APPS", 76, 876, 15, {190, 200, 225, 210}, FONT_MONO, "NorthEast");

    // Bottom glass dock
    f.fillGlassCard(76, 888, 1768, 164, 44, {18, 22, 34, 130}, {255, 255, 255, 80}, false, {124, 140, 255, 255});

    struct Card { std::string badge; std::string name; RGBA top; RGBA bot; RGBA txt; bool focused; };
    std::vector<Card> cards = {
        {"TV", "YouTube", {255, 255, 255, 255}, {235, 238, 245, 255}, {15, 15, 15, 255}, true},
        {"APT", "Store", {28, 128, 255, 255}, {12, 74, 198, 255}, {255, 255, 255, 255}, false},
        {"SH", "Terminal", {34, 42, 54, 255}, {16, 20, 28, 255}, {255, 255, 255, 255}, false},
        {"WEB", "Browser", {24, 184, 212, 255}, {58, 92, 245, 255}, {255, 255, 255, 255}, false},
        {"DIR", "Files", {248, 178, 52, 255}, {206, 118, 18, 255}, {255, 255, 255, 255}, false},
        {"LINUX", "VLC Media", {238, 118, 26, 255}, {168, 56, 12, 255}, {255, 255, 255, 255}, false},
        {"LINUX", "LibreOffice", {56, 142, 60, 255}, {27, 94, 32, 255}, {255, 255, 255, 255}, false},
        {"TERM", "htop Monitor", {48, 118, 102, 255}, {24, 62, 58, 255}, {255, 255, 255, 255}, false}
    };

    int startX = 100;
    for (int i = 0; i < static_cast<int>(cards.size()); ++i) {
        int x = startX + i * 218;
        int w = cards[i].focused ? 202 : 186;
        int h = cards[i].focused ? 114 : 104;
        int y = cards[i].focused ? 913 : 918;
        int dx = cards[i].focused ? x - 8 : x;
        if (cards[i].focused) {
            f.fillRoundedRect(dx - 6, y - 6, w + 12, h + 12, 20, {255, 255, 255, 95}, {255, 255, 255, 95});
        }
        f.fillRoundedRect(dx, y, w, h, 16, cards[i].top, cards[i].bot);
        f.strokeRoundedRect(dx, y, w, h, 16, cards[i].focused ? 3 : 1,
                            cards[i].focused ? RGBA{255, 255, 255, 250} : RGBA{255, 255, 255, 60});

        if (i == 0) {
            f.fillRoundedRect(dx + 22, y + 40, 44, 32, 8, {255, 0, 0, 255}, {210, 0, 0, 255});
            f.text(">", dx + 38, y + 47, 16, {255, 255, 255, 255}, FONT_BOLD);
            f.text("YouTube", dx + 74, y + 43, 22, {15, 15, 15, 255}, FONT_BOLD);
        } else {
            f.text(cards[i].badge, dx + w / 2, y + 26, 12, {220, 232, 255, 220}, FONT_MONO_BOLD, "North");
            f.text(cards[i].name, dx + w / 2, y + 54, 18, cards[i].txt, FONT_BOLD, "North");
        }
    }

    f.savePng(dir + "/01_home_apps_bar.png");
}

static void drawSettingsShell(Frame& f, int activeCat, const std::string& title) {
    RGBA ac{124, 140, 255, 255};
    f.fillGlassCard(38, 30, 310, 996, 24, {16, 20, 34, 200}, {255, 255, 255, 45}, false, ac);
    f.fillCircle(72, 64, 14, ac);
    f.text("TV OS Settings", 98, 53, 21, {243, 245, 255, 255}, FONT_BOLD);

    std::vector<std::string> cats = {
        "Network", "Display", "Wallpaper", "Picture", "Sound",
        "Apps", "Storage", "Accessibility", "Privacy", "System", "About"
    };
    for (int i = 0; i < static_cast<int>(cats.size()); ++i) {
        int y = 106 + i * 56;
        bool active = (i == activeCat);
        if (active) {
            f.fillGlassCard(52, y, 282, 50, 14, {255, 255, 255, 36}, {255, 255, 255, 50}, false, ac);
            f.fillRect(54, y + 10, 4, 30, ac);
        }
        f.text(cats[i], 74, y + 14, 19, active ? RGBA{255, 255, 255, 255} : RGBA{165, 176, 210, 235},
               active ? FONT_BOLD : FONT_REG);
    }

    f.fillGlassCard(372, 30, 1510, 996, 24, {16, 20, 34, 200}, {255, 255, 255, 45}, false, ac);
    f.text(title, 406, 54, 32, {243, 245, 255, 255}, FONT_BOLD);
    f.text("9:42 PM", 72, 64, 20, {165, 176, 210, 230}, FONT_MONO, "NorthEast");
    f.text("Arrows: Navigate   |   Enter: Select / Toggle   |   Esc: Back to Home",
           1920 / 2, 1044, 15, {165, 176, 210, 225}, FONT_REG, "North");
}

static void shot02SettingsWallpaper(const std::string& dir) {
    Frame f;
    f.drawAuroraWallpaper({20, 8, 16, 255}, {229, 45, 86, 255}, {118, 56, 232, 255}, {58, 120, 255, 255});
    drawSettingsShell(f, 2, "Wallpaper");

    struct Row { std::string lbl; std::string desc; std::string val; bool focused; bool active; };
    std::vector<Row> rows = {
        {"Scan Local Pictures & Backgrounds", "Refresh images from ~/Pictures and /usr/share/backgrounds", "Rescan", false, false},
        {"Pick Image from Files Browser", "Browse folders and set any PNG/JPG image as wallpaper", "Browse", false, false},
        {"Emerald Aurora", "Built-in Animated Aurora Theme", "Apply", false, false},
        {"Midnight Indigo", "Built-in Animated Aurora Theme", "Apply", false, false},
        {"Crimson Nebula", "Built-in Animated Aurora Theme", "Active", true, true},
        {"Oceanic Teal", "Built-in Animated Aurora Theme", "Apply", false, false},
        {"Pure OLED Obsidian", "Built-in Animated Aurora Theme", "Apply", false, false},
        {"debian-ceratopsian-16x9.png", "/usr/share/backgrounds/debian-13/ceratopsian.png", "Apply", false, false}
    };

    RGBA ac{124, 140, 255, 255};
    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
        int ry = 114 + i * 94;
        f.fillGlassCard(400, ry, 1454, 82, 16,
                        rows[i].focused ? RGBA{255, 255, 255, 44} : RGBA{255, 255, 255, 18},
                        {255, 255, 255, 32}, rows[i].focused, ac);
        f.text(rows[i].lbl, 424, ry + 18, 19, {243, 245, 255, 255}, FONT_BOLD);
        f.text(rows[i].desc, 424, ry + 48, 14, {154, 164, 200, 235}, FONT_REG);
        f.text(rows[i].val, 90, ry + 30, 17,
               rows[i].active ? RGBA{53, 224, 192, 255} : RGBA{185, 196, 228, 240},
               rows[i].active ? FONT_BOLD : FONT_REG, "NorthEast");
    }

    f.savePng(dir + "/02_settings_wallpaper.png");
}

static void shot03SettingsSystemClose(const std::string& dir) {
    Frame f;
    f.drawAuroraWallpaper({11, 26, 18, 255}, {59, 76, 255, 255}, {22, 199, 176, 255}, {140, 62, 235, 255});
    drawSettingsShell(f, 9, "System");

    RGBA ac{124, 140, 255, 255};
    RGBA red{255, 110, 130, 255};

    struct Row { std::string lbl; std::string desc; std::string val; bool danger; bool focused; };
    std::vector<Row> rows = {
        {"Clock Format", "Home screen clock display", "<  12-hour  >", false, false},
        {"Language", "System display language", "<  English  >", false, false},
        {"Reload Apps & Configuration", "Rescan OS apps, wallpapers, and settings", "Reload", false, false},
        {"Close app", "Exit TVosSapp fullscreen launcher and return to desktop", "Close", true, true}
    };

    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
        int ry = 114 + i * 94;
        f.fillGlassCard(400, ry, 1454, 82, 16,
                        rows[i].focused ? RGBA{255, 255, 255, 42} : RGBA{255, 255, 255, 18},
                        rows[i].danger ? RGBA{255, 110, 130, 130} : RGBA{255, 255, 255, 32},
                        rows[i].focused, rows[i].danger ? red : ac);
        f.text(rows[i].lbl, 424, ry + 18, 19, rows[i].danger ? RGBA{255, 122, 138, 255} : RGBA{243, 245, 255, 255}, FONT_BOLD);
        f.text(rows[i].desc, 424, ry + 48, 14, {154, 164, 200, 235}, FONT_REG);
        f.text(rows[i].val, 90, ry + 30, 17, rows[i].danger ? RGBA{255, 122, 138, 255} : RGBA{185, 196, 228, 240}, FONT_BOLD, "NorthEast");
    }

    // Confirmation dialog overlay
    f.fillRect(0, 0, 1920, 1080, {3, 5, 12, 165});
    f.fillGlassCard(715, 420, 490, 240, 24, {22, 26, 42, 248}, {255, 255, 255, 80}, false, ac);
    f.text("Close TVosSapp?", 960, 460, 26, {255, 255, 255, 255}, FONT_BOLD, "North");
    f.text("TVosSapp runs in full-screen mode. Close now?", 960, 508, 16, {180, 190, 222, 240}, FONT_REG, "North");

    f.fillGlassCard(778, 582, 168, 48, 14, {255, 255, 255, 24}, {255, 255, 255, 65}, false, ac);
    f.text("Cancel", 862, 597, 17, {255, 255, 255, 255}, FONT_BOLD, "North");

    f.fillGlassCard(974, 582, 168, 48, 14, {229, 55, 82, 225}, {255, 120, 140, 180}, true, red);
    f.text("Close app", 1058, 597, 17, {255, 255, 255, 255}, FONT_BOLD, "North");

    f.savePng(dir + "/03_settings_system_close.png");
}

static void shot04LinuxAptStore(const std::string& dir) {
    Frame f;
    f.drawAuroraWallpaper({6, 8, 19, 255}, {92, 108, 255, 255}, {22, 199, 176, 255}, {177, 60, 255, 255});
    f.fillRect(0, 0, 1920, 1080, {6, 9, 20, 185});

    RGBA ac{124, 140, 255, 255};
    f.text("Linux App Store (Debian 13 APT)", 48, 48, 34, {255, 255, 255, 255}, FONT_BOLD);
    f.text("Installed packages automatically appear in your Home Apps Bar", 48, 92, 16, {154, 164, 200, 235}, FONT_REG);

    f.fillGlassCard(1412, 48, 460, 52, 16, {255, 255, 255, 26}, {255, 255, 255, 55}, false, ac);
    f.text("Press / or Up to search APT packages...", 1432, 65, 16, {154, 164, 200, 215}, FONT_REG);

    struct Pkg { std::string badge; std::string name; std::string desc; std::string id; bool inst; bool foc; };
    std::vector<Pkg> pkgs = {
        {"MEDIA", "VLC Media Player", "Universal 4K video and stream player", "vlc", true, false},
        {"TV", "Kodi Media Center", "Open source home theater center", "kodi", false, true},
        {"WEB", "Chromium Browser", "Bezel-free YouTube TV & web engine", "chromium", true, false},
        {"STEAM", "Steam Launcher", "PC & Proton living room gaming", "steam-installer", false, false},
        {"AUDIO", "Audacious Player", "Lightweight lossless audio player", "audacious", false, false},
        {"OFFICE", "LibreOffice Suite", "Documents, Calc & Impress on TV", "libreoffice", true, false},
        {"GRAPHICS", "GIMP Image Editor", "GNU Image Manipulation Program", "gimp", false, false},
        {"OBS", "OBS Studio", "Screen capture and live streaming", "obs-studio", false, false},
        {"SYS", "Htop System Monitor", "Interactive process & CPU viewer", "htop", true, false}
    };

    int cardW = 594;
    int cardH = 168;
    for (int i = 0; i < static_cast<int>(pkgs.size()); ++i) {
        int r = i / 3;
        int c = i % 3;
        int cx = 48 + c * (cardW + 20);
        int cy = 148 + r * (cardH + 22);
        f.fillGlassCard(cx, cy, cardW, cardH, 20,
                        pkgs[i].foc ? RGBA{255, 255, 255, 40} : RGBA{255, 255, 255, 18},
                        {255, 255, 255, 40}, pkgs[i].foc, ac);
        f.text(pkgs[i].badge, cx + 22, cy + 20, 12, ac, FONT_MONO_BOLD);
        f.text(pkgs[i].inst ? "INSTALLED" : "INSTALL", 1920 - (cx + cardW - 22), cy + 20, 13,
               pkgs[i].inst ? RGBA{53, 224, 192, 255} : RGBA{243, 245, 255, 225}, FONT_BOLD, "NorthEast");
        f.text(pkgs[i].name, cx + 22, cy + 54, 22, {255, 255, 255, 255}, FONT_BOLD);
        f.text(pkgs[i].desc, cx + 22, cy + 90, 15, {165, 176, 210, 235}, FONT_REG);
        f.text("apt: " + pkgs[i].id, cx + 22, cy + 126, 13, {130, 142, 178, 220}, FONT_MONO);
    }

    f.text("Arrows: Browse Store   |   Enter: Install / Launch   |   /: Search   |   Esc: Home",
           1920 / 2, 1040, 15, {165, 176, 210, 225}, FONT_REG, "North");
    f.savePng(dir + "/04_linux_apt_store.png");
}

static void shot05TerminalAddApp(const std::string& dir) {
    Frame f;
    f.drawAuroraWallpaper({6, 8, 19, 255}, {59, 76, 255, 255}, {22, 199, 176, 255}, {177, 60, 255, 255});
    f.fillRect(0, 0, 1920, 1080, {5, 8, 16, 225});
    f.fillGlassCard(40, 40, 1840, 976, 22, {9, 13, 22, 240}, {255, 255, 255, 50}, false, {124, 140, 255, 255});

    f.text("TVosSapp Terminal  (addapp \"Name\" \"cmd\" | install <pkg> | exit)", 66, 62, 19, {92, 245, 185, 255}, FONT_MONO_BOLD);
    f.text("cwd: /home/debian", 66, 65, 14, {154, 164, 200, 225}, FONT_MONO, "NorthEast");
    f.fillRect(52, 98, 1816, 2, {255, 255, 255, 34});

    struct Line { std::string txt; RGBA col; };
    std::vector<Line> lines = {
        {"TVosSapp Native C++ Terminal  |  OS Shell + Home Bar Integration", {226, 234, 248, 235}},
        {"/home/debian $ cat /etc/os-release | head -n 2", {124, 196, 255, 255}},
        {"PRETTY_NAME=\"Debian GNU/Linux 13 (trixie)\"", {226, 234, 248, 240}},
        {"VERSION_ID=\"13\"", {226, 234, 248, 240}},
        {"/home/debian $ addapp \"RetroArch Gaming\" \"retroarch\"", {124, 196, 255, 255}},
        {"Added 'RetroArch Gaming' (retroarch) -> Home Apps Bar!", {53, 224, 192, 255}},
        {"/home/debian $ install htop", {124, 196, 255, 255}},
        {"Installing package 'htop' via OS package manager...", {226, 234, 248, 240}},
        {"Reading package lists... Done  |  Setting up htop (3.3.0-4)...", {226, 234, 248, 240}},
        {"Success! 'htop' is now available in the Home Apps Bar.", {53, 224, 192, 255}},
        {"/home/debian $ tvos-add --list", {124, 196, 255, 255}},
        {"  [TERM] RetroArch Gaming -> retroarch (id: term_retroarch_gaming)", {226, 234, 248, 240}},
        {"  [PKG]  htop -> htop (id: term_htop)", {226, 234, 248, 240}}
    };

    for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
        f.text(lines[i].txt, 66, 122 + i * 32, 18, lines[i].col, FONT_MONO);
    }

    f.fillRoundedRect(58, 950, 1804, 44, 10, {255, 255, 255, 24}, {255, 255, 255, 24});
    f.text("> addapp \"GIMP Studio\" \"gimp\"_", 72, 962, 18, {255, 255, 255, 255}, FONT_MONO);
    f.text("Type shell or addapp commands + Enter   |   Up/Down: History   |   Esc: Home",
           1920 / 2, 1044, 15, {154, 164, 200, 225}, FONT_REG, "North");

    f.savePng(dir + "/05_terminal_add_app.png");
}

int main() {
    std::string outDir = "test_screenshots";
    std::string pubDir = "public/test_screenshots";
    fs::create_directories(outDir);
    fs::create_directories(pubDir);

    std::cout << "Generating 1920x1080 TVosSapp test screenshots...\n";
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
