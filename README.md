# TVosSapp — Pure C++20 Fullscreen Smart TV OS (Debian 13 & Windows)

GitHub Repository: **https://github.com/samirbinaziz0001-wq/TVosSapp**

TVosSapp is a pure C++20 + SDL2 hardware-accelerated full-screen TV OS launcher (zero HTML / zero WebView) built for **Debian 13 (`debian-13.8.0-amd64-netinst`)** and **Windows x64 (`.exe`)**.

---

## Linux (Debian 13) One-Line Download & Install Commands

Run on Debian 13 (`amd64`):

**Standard Edition:**
```bash
curl -fsSL https://raw.githubusercontent.com/samirbinaziz0001-wq/TVosSapp/main/install.sh | sudo bash
```

**No Mouse Edition** *(mouse completely turned off and hidden when fullscreen opens — pure D-Pad / arrow keys)*:
```bash
curl -fsSL https://raw.githubusercontent.com/samirbinaziz0001-wq/TVosSapp/main/install.sh | sudo bash -s -- --no-mouse
```

Then launch TVosSapp in full-screen mode:

```bash
tvossapp        # or tvossapp-nomouse for No Mouse Edition
```

---

## Windows `.exe` Download & Installation

Pre-built Windows binaries are compiled automatically by GitHub Actions:

1. Download **`TVosSapp-Setup.exe`** (Windows installer) or **`TVosSapp-windows-x64.zip`** (portable folder with `TVosSapp.exe` + `tvos-add.exe`) from:
   https://github.com/samirbinaziz0001-wq/TVosSapp/releases/latest
2. Run `TVosSapp-Setup.exe` or extract the zip and open `TVosSapp.exe`.

---

## Key Features

- **Pure C++20 Native Rendering**: SDL2 + SDL2_ttf + embedded `stb_image.h` with embedded Outfit & Bebas Neue fonts and original wallpaper — zero HTML, zero WebView, and zero runtime DLL dependencies on Windows (`TVosSapp.exe` static build).
- **1:1 Original UI + Vector Settings Icons**: Exact pixel-aligned Home dock, frosted glass Settings sidebar & rows with crisp C++ vector icons, Store overlay, and Terminal overlay.
- **Full-Screen Only + Exit Guard**: Always starts in borderless fullscreen. Pressing `Esc` or `Alt+F4` does not exit — to close the app, navigate to **Settings → System → Close app**.
- **Arrow Key / D-Pad Control**: Navigate everything using `Up`, `Down`, `Left`, `Right`, `Enter`, and `Esc`.
- **All OS Apps in Home Bar**: Automatically discovers all Debian `.desktop` applications (APT, Flatpak, Snap) and Windows Start Menu `.lnk` applications and places them in the Home Apps Bar.
- **Built-in Linux APT & Windows Winget Store**: Search and install OS packages inside TVosSapp; newly installed apps automatically join the Home Apps Bar.
- **Terminal Integration (`addapp` & `tvos-add`)**:
  - Inside TVosSapp Terminal: `addapp "VLC Media Player" "vlc"`
  - From any Linux/Windows terminal: `tvos-add "VLC Media Player" "vlc"` (auto-syncs live to Home Bar!)
- **In-App Browser Engine Lite (Persistent Cookies & Logins)**: Runs streaming and web apps (`Netflix`, `Prime Video`, `JioHotstar`, `Apple TV`, `Browser`, `Music`, and Store web apps) inside persistent browser profiles (`browser_engine_lite`). On Linux/Debian OS, the OS-native Browser & Engine default User-Agent uses `Mozilla/5.0 (SMART-TV; LINUX; Tizen 7.0) Cobalt/24.lts.10.1032622-gold, PONTUSM_TV_PONTUSM_2024/1120.6 (Samsung, QA65LS03DAWXXY, Wired)` (Windows default browser UA stays unchanged).
- **YouTube TV Mode with Esc Navigation & Exit Bridge**: Loads `https://youtube.com/tv` with all account data saved persistently; single `Esc` presses work normally inside YouTube TV (Back & Exit confirmation), while confirming Exit or holding `Esc` cleanly closes YouTube back to TVosSapp.
- **Wallpaper Settings**: Includes the original Matchday Showdown wallpaper, animated aurora themes, and local `~/Pictures` / `/usr/share/backgrounds` images in **Settings → Wallpaper** or **Files**.

---

## Test Screenshots

Real rendered 1920×1080 screenshots are included in [`test_screenshots/`](./test_screenshots):
- `01_home_apps_bar.png` — Home Apps Bar with YouTube TV, APT Store, Terminal, and OS/Terminal-added apps
- `02_settings_wallpaper.png` — Settings → Wallpaper selector
- `03_settings_system_close.png` — Settings → System with the `Close app` exit control & confirmation dialog
- `04_linux_apt_store.png` — Debian 13 APT / Windows Winget App Store
- `05_terminal_add_app.png` — Interactive Terminal adding an app to the Home Bar
