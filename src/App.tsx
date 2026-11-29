import { useState } from 'react';
import {
  Check,
  Copy,
  Download,
  ExternalLink,
  FileCode2,
  FolderOpen,
  Image as ImageIcon,
  Monitor,
  Settings,
  Terminal,
  Tv,
} from 'lucide-react';

import cmakeRaw from '../CMakeLists.txt?raw';
import installShRaw from '../install.sh?raw';
import buildYmlRaw from '../.github/workflows/build.yml?raw';
import mainCppRaw from '../cpp/src/main.cpp?raw';
import typesHppRaw from '../cpp/src/types.hpp?raw';
import rendererHppRaw from '../cpp/src/renderer.hpp?raw';
import rendererCppRaw from '../cpp/src/renderer.cpp?raw';
import tvOsAppCppRaw from '../cpp/src/tv_os_app.cpp?raw';
import tvOsAppHppRaw from '../cpp/src/tv_os_app.hpp?raw';
import platformLinuxRaw from '../cpp/src/platform_linux.cpp?raw';
import platformWindowsRaw from '../cpp/src/platform_windows.cpp?raw';
import tvosAddRaw from '../cpp/src/tvos_add.cpp?raw';
import browserEngineHppRaw from '../cpp/src/browser_engine.hpp?raw';
import browserEngineCppRaw from '../cpp/src/browser_engine.cpp?raw';

type TabId = 'overview' | 'screenshots' | 'source';

interface ScreenshotItem {
  id: string;
  file: string;
  title: string;
  caption: string;
}

interface SourceFileItem {
  path: string;
  language: string;
  content: string;
}

const REPO_URL = 'https://github.com/samirbinaziz0001-wq/TVosSapp';
const LINUX_INSTALL_CMD =
  'curl -fsSL https://raw.githubusercontent.com/samirbinaziz0001-wq/TVosSapp/main/install.sh | sudo bash';
const LINUX_NOMOUSE_CMD =
  'curl -fsSL https://raw.githubusercontent.com/samirbinaziz0001-wq/TVosSapp/main/install.sh | sudo bash -s -- --no-mouse';
const TERMINAL_ADD_CMD = 'tvos-add "VLC Media" "vlc"';

const SCREENSHOTS: ScreenshotItem[] = [
  {
    id: 'home',
    file: '/test_screenshots/01_home_apps_bar.png',
    title: '01 · Home Apps Bar (Full-Screen Default)',
    caption:
      '1:1 C++20 native render with embedded Matchday Showdown wallpaper, Outfit & Bebas Neue typography, YouTube TV Mode, Netflix, Prime Video, JioHotstar, Apple TV, Store, Terminal, Browser, Files, Music, and discovered Debian/Windows/Terminal apps.',
  },
  {
    id: 'wallpaper',
    file: '/test_screenshots/02_settings_wallpaper.png',
    title: '02 · Settings → Wallpaper & Vector Icons',
    caption:
      'Frosted glass 19rem sidebar with crisp C++ vector icons for every Settings category, defaulting to the original Matchday Showdown wallpaper plus Aurora themes and ~/Pictures or /usr/share/backgrounds.',
  },
  {
    id: 'close',
    file: '/test_screenshots/03_settings_system_close.png',
    title: '03 · Settings → System → Close app',
    caption:
      'Fullscreen exit guard: Esc and Alt+F4 stay inside the launcher; closing happens strictly through Settings → System → Close app confirmation.',
  },
  {
    id: 'store',
    file: '/test_screenshots/04_linux_apt_store.png',
    title: '04 · Linux APT / Windows Winget Store',
    caption:
      'Floating glass 4-column Store overlay with vector app icons, curated TV apps, and real Debian 13 APT / Windows Winget search & installation.',
  },
  {
    id: 'terminal',
    file: '/test_screenshots/05_terminal_add_app.png',
    title: '05 · Interactive Terminal & Home Bar Sync',
    caption:
      'Run OS shell commands or `addapp "App" "cmd"` / `tvos-add` to pin new apps directly into the Home Apps Bar.',
  },
];

const SOURCE_FILES: SourceFileItem[] = [
  { path: 'cpp/src/main.cpp', language: 'C++20', content: mainCppRaw },
  { path: 'cpp/src/types.hpp', language: 'C++20', content: typesHppRaw },
  { path: 'cpp/src/renderer.hpp', language: 'C++20', content: rendererHppRaw },
  { path: 'cpp/src/renderer.cpp', language: 'C++20 SDL2', content: rendererCppRaw },
  { path: 'cpp/src/tv_os_app.hpp', language: 'C++20', content: tvOsAppHppRaw },
  { path: 'cpp/src/tv_os_app.cpp', language: 'C++20', content: tvOsAppCppRaw },
  { path: 'cpp/src/platform_linux.cpp', language: 'C++20 (Debian 13)', content: platformLinuxRaw },
  { path: 'cpp/src/platform_windows.cpp', language: 'C++20 (Windows)', content: platformWindowsRaw },
  { path: 'cpp/src/tvos_add.cpp', language: 'C++20 CLI', content: tvosAddRaw },
  { path: 'cpp/src/browser_engine.hpp', language: 'C++20', content: browserEngineHppRaw },
  { path: 'cpp/src/browser_engine.cpp', language: 'C++20', content: browserEngineCppRaw },
  { path: 'CMakeLists.txt', language: 'CMake', content: cmakeRaw },
  { path: 'install.sh', language: 'Bash', content: installShRaw },
  { path: '.github/workflows/build.yml', language: 'GitHub Actions', content: buildYmlRaw },
];

export default function App() {
  const [activeTab, setActiveTab] = useState<TabId>('overview');
  const [copiedKey, setCopiedKey] = useState<string | null>(null);
  const [selectedShot, setSelectedShot] = useState<ScreenshotItem>(SCREENSHOTS[0]);
  const [selectedFile, setSelectedFile] = useState<SourceFileItem>(SOURCE_FILES[0]);

  const copyText = (key: string, value: string) => {
    navigator.clipboard.writeText(value);
    setCopiedKey(key);
    setTimeout(() => {
      setCopiedKey((prev) => (prev === key ? null : prev));
    }, 1800);
  };

  return (
    <div className="min-h-screen bg-[#070910] text-zinc-100 flex flex-col">
      {/* 3-Zone Top Bar */}
      <header className="sticky top-0 z-30 border-b border-white/10 bg-[#070910]/90 backdrop-blur-md">
        <div className="max-w-7xl mx-auto px-6 h-16 flex items-center justify-between gap-4">
          <div className="flex items-center gap-3">
            <div className="w-8 h-8 rounded-lg bg-indigo-500/20 border border-indigo-400/40 flex items-center justify-center text-indigo-300">
              <Tv className="w-4 h-4" />
            </div>
            <div>
              <span className="font-semibold tracking-tight text-zinc-50">TVosSapp</span>
              <span className="ml-2.5 text-xs font-mono text-zinc-400">C++20 / SDL2</span>
            </div>
          </div>

          <nav className="flex items-center gap-1 bg-white/[0.03] border border-white/10 rounded-lg p-1">
            <button
              type="button"
              onClick={() => setActiveTab('overview')}
              className={`px-3.5 py-1.5 rounded-md text-sm font-medium transition-colors ${
                activeTab === 'overview'
                  ? 'bg-indigo-500 text-white'
                  : 'text-zinc-400 hover:text-zinc-100'
              }`}
            >
              Install &amp; Architecture
            </button>
            <button
              type="button"
              onClick={() => setActiveTab('screenshots')}
              className={`px-3.5 py-1.5 rounded-md text-sm font-medium transition-colors ${
                activeTab === 'screenshots'
                  ? 'bg-indigo-500 text-white'
                  : 'text-zinc-400 hover:text-zinc-100'
              }`}
            >
              Test Screenshots (5)
            </button>
            <button
              type="button"
              onClick={() => setActiveTab('source')}
              className={`px-3.5 py-1.5 rounded-md text-sm font-medium transition-colors ${
                activeTab === 'source'
                  ? 'bg-indigo-500 text-white'
                  : 'text-zinc-400 hover:text-zinc-100'
              }`}
            >
              C++ Source Files
            </button>
          </nav>

          <a
            href={REPO_URL}
            target="_blank"
            rel="noreferrer"
            className="inline-flex items-center gap-2 px-3.5 py-1.5 rounded-lg bg-white/[0.06] hover:bg-white/[0.11] border border-white/10 text-sm font-medium text-zinc-100 transition-colors"
          >
            <span>GitHub Repo</span>
            <ExternalLink className="w-3.5 h-3.5 text-zinc-400" />
          </a>
        </div>
      </header>

      <main className="flex-1 max-w-7xl w-full mx-auto px-6 py-8">
        {activeTab === 'overview' && (
          <div className="space-y-8">
            {/* Hero / Install Commands */}
            <section className="grid grid-cols-1 lg:grid-cols-12 gap-6">
              <div className="lg:col-span-7 bg-[#0d111a] border border-white/10 rounded-xl p-6 flex flex-col justify-between">
                <div>
                  <p className="text-xs font-mono uppercase tracking-wider text-indigo-400 mb-2">
                    Debian 13 (debian-13.8.0-amd64-netinst) &amp; Linux
                  </p>
                  <h1 className="text-2xl font-semibold tracking-tight text-zinc-50 mb-2">
                    Pure C++20 Fullscreen Smart TV OS
                  </h1>
                  <p className="text-sm text-zinc-400 leading-relaxed mb-5">
                    Hardware-accelerated SDL2 native launcher (zero HTML) controlled via arrow keys.
                    Connects automatically with all installed Debian `.desktop` apps, Windows Start Menu apps,
                    APT/Winget App Store, Terminal `addapp` sync, and bezel-free YouTube TV mode.
                  </p>
                </div>

                <div className="space-y-3">
                  <div className="text-xs font-medium text-zinc-300">
                    Debian 13 Standard Edition — One-Line Install Command
                  </div>
                  <div className="flex items-center justify-between gap-3 bg-[#06080e] border border-white/10 rounded-lg px-4 py-3">
                    <code className="text-xs sm:text-sm font-mono text-emerald-300 overflow-x-auto whitespace-nowrap">
                      {LINUX_INSTALL_CMD}
                    </code>
                    <button
                      type="button"
                      onClick={() => copyText('linux', LINUX_INSTALL_CMD)}
                      className="shrink-0 inline-flex items-center gap-1.5 px-3 py-1.5 rounded-md bg-white/[0.07] hover:bg-white/[0.14] text-xs font-medium text-zinc-100 transition-colors"
                    >
                      {copiedKey === 'linux' ? (
                        <>
                          <Check className="w-3.5 h-3.5 text-emerald-400" />
                          <span>Copied</span>
                        </>
                      ) : (
                        <>
                          <Copy className="w-3.5 h-3.5" />
                          <span>Copy</span>
                        </>
                      )}
                    </button>
                  </div>

                  <div className="text-xs font-medium text-amber-300 pt-1">
                    Debian 13 No Mouse Edition — Mouse Off &amp; Hidden in Fullscreen
                  </div>
                  <div className="flex items-center justify-between gap-3 bg-[#06080e] border border-amber-400/20 rounded-lg px-4 py-3">
                    <code className="text-xs sm:text-sm font-mono text-amber-200 overflow-x-auto whitespace-nowrap">
                      {LINUX_NOMOUSE_CMD}
                    </code>
                    <button
                      type="button"
                      onClick={() => copyText('nomouse', LINUX_NOMOUSE_CMD)}
                      className="shrink-0 inline-flex items-center gap-1.5 px-3 py-1.5 rounded-md bg-white/[0.07] hover:bg-white/[0.14] text-xs font-medium text-zinc-100 transition-colors"
                    >
                      {copiedKey === 'nomouse' ? (
                        <>
                          <Check className="w-3.5 h-3.5 text-emerald-400" />
                          <span>Copied</span>
                        </>
                      ) : (
                        <>
                          <Copy className="w-3.5 h-3.5" />
                          <span>Copy</span>
                        </>
                      )}
                    </button>
                  </div>

                  <div className="flex flex-wrap items-center justify-between gap-3 pt-1 text-xs text-zinc-400">
                    <span>
                      Add any app from terminal:{' '}
                      <code className="font-mono text-zinc-200">{TERMINAL_ADD_CMD}</code>
                    </span>
                    <button
                      type="button"
                      onClick={() => copyText('add', TERMINAL_ADD_CMD)}
                      className="text-indigo-400 hover:text-indigo-300 font-medium"
                    >
                      {copiedKey === 'add' ? 'Copied command' : 'Copy tvos-add'}
                    </button>
                  </div>
                </div>
              </div>

              <div className="lg:col-span-5 bg-[#0d111a] border border-white/10 rounded-xl p-6 flex flex-col justify-between">
                <div>
                  <p className="text-xs font-mono uppercase tracking-wider text-sky-400 mb-2">
                    Windows x64 (.exe) + GitHub Actions CI
                  </p>
                  <h2 className="text-xl font-semibold tracking-tight text-zinc-50 mb-2">
                    Automated Cross-Platform Builds
                  </h2>
                  <p className="text-sm text-zinc-400 leading-relaxed mb-5">
                    GitHub Actions builds <code className="font-mono text-zinc-200">tvossapp-linux-amd64.deb</code>,{' '}
                    <code className="font-mono text-zinc-200">tvossapp-nomouse-linux-amd64.deb</code> (No Mouse Edition),
                    and fully static zero-DLL <code className="font-mono text-zinc-200">TVosSapp.exe</code> +{' '}
                    <code className="font-mono text-zinc-200">TVosSapp-Setup.exe</code>.
                  </p>
                </div>

                <div className="space-y-2.5">
                  <a
                    href={`${REPO_URL}/releases/latest/download/TVosSapp-Setup.exe`}
                    target="_blank"
                    rel="noreferrer"
                    className="w-full flex items-center justify-between px-4 py-2.5 rounded-lg bg-indigo-500 hover:bg-indigo-400 text-white text-sm font-medium transition-colors"
                  >
                    <span className="inline-flex items-center gap-2">
                      <Download className="w-4 h-4" />
                      Download TVosSapp-Setup.exe (Windows x64)
                    </span>
                    <ExternalLink className="w-4 h-4 opacity-80" />
                  </a>
                  <a
                    href={`${REPO_URL}/releases/latest/download/tvossapp-linux-amd64.deb`}
                    target="_blank"
                    rel="noreferrer"
                    className="w-full flex items-center justify-between px-4 py-2.5 rounded-lg bg-white/[0.06] hover:bg-white/[0.11] border border-white/10 text-zinc-100 text-sm font-medium transition-colors"
                  >
                    <span className="inline-flex items-center gap-2">
                      <Download className="w-4 h-4" />
                      Download tvossapp-linux-amd64.deb (Debian 13)
                    </span>
                    <ExternalLink className="w-4 h-4 opacity-70" />
                  </a>
                  <a
                    href={`${REPO_URL}/releases/latest/download/tvossapp-nomouse-linux-amd64.deb`}
                    target="_blank"
                    rel="noreferrer"
                    className="w-full flex items-center justify-between px-4 py-2.5 rounded-lg bg-white/[0.06] hover:bg-white/[0.11] border border-amber-400/25 text-amber-100 text-sm font-medium transition-colors"
                  >
                    <span className="inline-flex items-center gap-2">
                      <Download className="w-4 h-4 text-amber-300" />
                      Download tvossapp-nomouse-linux-amd64.deb (No Mouse Edition)
                    </span>
                    <ExternalLink className="w-4 h-4 opacity-70" />
                  </a>
                </div>
              </div>
            </section>

            {/* Core Capabilities Grid */}
            <section className="grid grid-cols-1 md:grid-cols-2 lg:grid-cols-4 gap-4">
              <div className="bg-[#0d111a] border border-white/10 rounded-xl p-5">
                <Monitor className="w-5 h-5 text-indigo-400 mb-3" />
                <h3 className="text-sm font-semibold text-zinc-100 mb-1">Full-Screen Exit Guard</h3>
                <p className="text-xs text-zinc-400 leading-relaxed">
                  Opens strictly in borderless fullscreen. <code className="font-mono text-zinc-200">Esc</code> stays on
                  Home; closing only works via <strong className="text-zinc-200">Settings → System → Close app</strong>.
                </p>
              </div>
              <div className="bg-[#0d111a] border border-white/10 rounded-xl p-5">
                <Tv className="w-5 h-5 text-rose-400 mb-3" />
                <h3 className="text-sm font-semibold text-zinc-100 mb-1">Browser Engine Lite + YouTube TV</h3>
                <p className="text-xs text-zinc-400 leading-relaxed">
                  Persistent Browser Engine Lite saves logins &amp; uses the Samsung{' '}
                  <code className="font-mono text-zinc-200">Tizen 7.0 / Cobalt/24</code> User-Agent across Linux OS
                  browsers (leaving Windows default UA unchanged), with native <code className="font-mono text-zinc-200">Esc</code>{' '}
                  working inside <code className="font-mono text-zinc-200">youtube.com/tv</code> and returning cleanly on Exit.
                </p>
              </div>
              <div className="bg-[#0d111a] border border-white/10 rounded-xl p-5">
                <Terminal className="w-5 h-5 text-emerald-400 mb-3" />
                <h3 className="text-sm font-semibold text-zinc-100 mb-1">OS &amp; Terminal App Bar</h3>
                <p className="text-xs text-zinc-400 leading-relaxed">
                  Discovers all Debian <code className="font-mono text-zinc-200">.desktop</code> &amp; Windows Start Menu
                  apps, plus live-syncs apps added via <code className="font-mono text-zinc-200">tvos-add</code>.
                </p>
              </div>
              <div className="bg-[#0d111a] border border-white/10 rounded-xl p-5">
                <Settings className="w-5 h-5 text-amber-400 mb-3" />
                <h3 className="text-sm font-semibold text-zinc-100 mb-1">Wallpaper &amp; APT Store</h3>
                <p className="text-xs text-zinc-400 leading-relaxed">
                  Change animated aurora or local <code className="font-mono text-zinc-200">~/Pictures</code> wallpapers
                  in Settings and install Linux/Windows apps inside the built-in Store.
                </p>
              </div>
            </section>

            {/* Preview strip of test screenshots */}
            <section className="bg-[#0d111a] border border-white/10 rounded-xl p-6">
              <div className="flex items-center justify-between mb-4">
                <div>
                  <h2 className="text-base font-semibold text-zinc-100">
                    Generated Test Screenshots (<code className="font-mono text-indigo-300">test_screenshots/</code>)
                  </h2>
                  <p className="text-xs text-zinc-400 mt-0.5">
                    1920×1080 frames rendered natively by <code className="font-mono">cpp/tests/generate_test_screenshots.cpp</code>
                  </p>
                </div>
                <button
                  type="button"
                  onClick={() => setActiveTab('screenshots')}
                  className="text-xs font-medium text-indigo-400 hover:text-indigo-300"
                >
                  Open full gallery →
                </button>
              </div>
              <div className="grid grid-cols-1 sm:grid-cols-2 lg:grid-cols-5 gap-3">
                {SCREENSHOTS.map((shot) => (
                  <button
                    key={shot.id}
                    type="button"
                    onClick={() => {
                      setSelectedShot(shot);
                      setActiveTab('screenshots');
                    }}
                    className="group text-left bg-[#070910] border border-white/10 hover:border-indigo-400/50 rounded-lg overflow-hidden transition-colors"
                  >
                    <div className="aspect-video bg-black overflow-hidden">
                      <img
                        src={shot.file}
                        alt={shot.title}
                        className="w-full h-full object-cover group-hover:scale-[1.02] transition-transform"
                      />
                    </div>
                    <div className="p-2.5">
                      <div className="text-xs font-medium text-zinc-200 truncate">{shot.title}</div>
                    </div>
                  </button>
                ))}
              </div>
            </section>
          </div>
        )}

        {activeTab === 'screenshots' && (
          <div className="grid grid-cols-1 lg:grid-cols-12 gap-6">
            <aside className="lg:col-span-4 space-y-2">
              <div className="flex items-center gap-2 text-xs font-mono uppercase tracking-wider text-zinc-400 px-1 mb-2">
                <FolderOpen className="w-3.5 h-3.5" />
                <span>test_screenshots/</span>
              </div>
              {SCREENSHOTS.map((shot) => {
                const active = selectedShot.id === shot.id;
                return (
                  <button
                    key={shot.id}
                    type="button"
                    onClick={() => setSelectedShot(shot)}
                    className={`w-full text-left p-3.5 rounded-xl border transition-colors ${
                      active
                        ? 'bg-indigo-500/15 border-indigo-400/50 text-zinc-50'
                        : 'bg-[#0d111a] border-white/10 text-zinc-300 hover:border-white/25'
                    }`}
                  >
                    <div className="flex items-center gap-2 text-sm font-medium">
                      <ImageIcon className="w-4 h-4 text-indigo-400 shrink-0" />
                      <span>{shot.title}</span>
                    </div>
                    <p className="text-xs text-zinc-400 mt-1.5 line-clamp-2">{shot.caption}</p>
                  </button>
                );
              })}
            </aside>

            <section className="lg:col-span-8 bg-[#0d111a] border border-white/10 rounded-xl p-5 space-y-4">
              <div className="flex flex-wrap items-center justify-between gap-2">
                <div>
                  <h2 className="text-lg font-semibold text-zinc-100">{selectedShot.title}</h2>
                  <p className="text-xs font-mono text-zinc-400">{selectedShot.file}</p>
                </div>
                <a
                  href={selectedShot.file}
                  download
                  className="inline-flex items-center gap-1.5 px-3 py-1.5 rounded-lg bg-white/[0.07] hover:bg-white/[0.12] border border-white/10 text-xs font-medium text-zinc-100"
                >
                  <Download className="w-3.5 h-3.5" />
                  <span>Download PNG</span>
                </a>
              </div>
              <div className="aspect-video w-full rounded-lg overflow-hidden border border-white/10 bg-black">
                <img src={selectedShot.file} alt={selectedShot.title} className="w-full h-full object-contain" />
              </div>
              <p className="text-sm text-zinc-300 leading-relaxed">{selectedShot.caption}</p>
            </section>
          </div>
        )}

        {activeTab === 'source' && (
          <div className="grid grid-cols-1 lg:grid-cols-12 gap-6">
            <aside className="lg:col-span-4 space-y-1.5">
              <div className="flex items-center gap-2 text-xs font-mono uppercase tracking-wider text-zinc-400 px-1 mb-2">
                <FileCode2 className="w-3.5 h-3.5" />
                <span>Pure C++20 &amp; CI Sources</span>
              </div>
              {SOURCE_FILES.map((file) => {
                const active = selectedFile.path === file.path;
                return (
                  <button
                    key={file.path}
                    type="button"
                    onClick={() => setSelectedFile(file)}
                    className={`w-full text-left px-3.5 py-2.5 rounded-lg border transition-colors flex items-center justify-between gap-2 ${
                      active
                        ? 'bg-indigo-500/15 border-indigo-400/50 text-zinc-50'
                        : 'bg-[#0d111a] border-white/10 text-zinc-300 hover:border-white/25'
                    }`}
                  >
                    <span className="font-mono text-xs truncate">{file.path}</span>
                    <span className="text-[11px] text-zinc-400 shrink-0">{file.language}</span>
                  </button>
                );
              })}
            </aside>

            <section className="lg:col-span-8 bg-[#0d111a] border border-white/10 rounded-xl overflow-hidden flex flex-col">
              <div className="px-4 py-3 border-b border-white/10 flex items-center justify-between gap-3 bg-[#0a0d15]">
                <span className="font-mono text-xs text-zinc-200">{selectedFile.path}</span>
                <button
                  type="button"
                  onClick={() => copyText('src', selectedFile.content)}
                  className="inline-flex items-center gap-1.5 px-2.5 py-1 rounded bg-white/[0.07] hover:bg-white/[0.14] text-xs font-medium text-zinc-100"
                >
                  {copiedKey === 'src' ? (
                    <>
                      <Check className="w-3.5 h-3.5 text-emerald-400" />
                      <span>Copied</span>
                    </>
                  ) : (
                    <>
                      <Copy className="w-3.5 h-3.5" />
                      <span>Copy file</span>
                    </>
                  )}
                </button>
              </div>
              <pre className="p-4 text-xs font-mono text-zinc-300 overflow-x-auto max-h-[68vh] leading-relaxed">
                <code>{selectedFile.content}</code>
              </pre>
            </section>
          </div>
        )}
      </main>
    </div>
  );
}
