#pragma once

#include <string>

namespace tvos::browser {

// Exact Smart TV User-Agent string for YouTube TV mode
inline constexpr const char* YOUTUBE_TV_USER_AGENT =
    "Mozilla/5.0 (SMART-TV; Linux; Tizen 9.0) AppleWebKit/537.36 "
    "(KHTML, like Gecko) SamsungBrowser/8.0 Chrome/120.0.6099.5 TV Safari/537.36";

inline constexpr const char* YOUTUBE_TV_URL = "https://youtube.com/tv";

struct EnginePaths {
    std::string engineRoot;
    std::string defaultProfileDir;
    std::string youtubeProfileDir;
    std::string uaExtensionDir;
    std::string firefoxProfileDir;
    std::string firefoxYoutubeProfileDir;
};

// Creates persistent browser engine directories, writes the YouTube TV User-Agent
// Spoofer extension (MV3 declarativeNetRequest + navigator spoof), and ensures
// Chromium/Firefox preferences preserve logins, cookies, and session state.
EnginePaths preparePersistentEngine(const std::string& configDir);

// Returns true if command is an http:// or https:// web URL
bool isWebUrl(const std::string& cmd);

// Returns true if URL points to YouTube TV (youtube.com/tv)
bool isYouTubeTvUrl(const std::string& url);

} // namespace tvos::browser
