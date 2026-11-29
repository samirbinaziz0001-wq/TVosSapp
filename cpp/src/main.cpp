#ifndef SDL_MAIN_HANDLED
#define SDL_MAIN_HANDLED
#endif

#include "platform.hpp"
#include "renderer.hpp"
#include "tv_os_app.hpp"

#include <SDL.h>
#include <SDL_ttf.h>
#include <cstdlib>
#include <cstring>
#include <iostream>

#ifdef _WIN32
#include <windows.h>
#endif

int main(int argc, char* argv[]) {
#ifdef TVOS_NO_MOUSE
    bool noMouseMode = true;
#else
    bool noMouseMode = false;
#endif
    for (int i = 1; i < argc; ++i) {
        if (argv[i] && (std::strcmp(argv[i], "--no-mouse") == 0 || std::strcmp(argv[i], "--nomouse") == 0)) {
            noMouseMode = true;
        }
    }

#ifdef _WIN32
    SetProcessDPIAware();
#endif

    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER | SDL_INIT_EVENTS) != 0) {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << "\n";
        return 1;
    }

    if (TTF_Init() != 0) {
        std::cerr << "TTF_Init failed: " << TTF_GetError() << "\n";
        SDL_Quit();
        return 1;
    }

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0");

    // Always launch strictly in borderless full-screen mode by default
    SDL_DisplayMode dm{};
    int dispW = 1920;
    int dispH = 1080;
    if (SDL_GetDesktopDisplayMode(0, &dm) == 0 && dm.w > 0 && dm.h > 0) {
        dispW = dm.w;
        dispH = dm.h;
    }

    SDL_Window* window = SDL_CreateWindow(
        noMouseMode ? "TV OS (No Mouse Edition)" : "TV OS",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        dispW,
        dispH,
        SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_ALLOW_HIGHDPI
    );

    if (!window) {
        std::cerr << "SDL_CreateWindow failed: " << SDL_GetError() << "\n";
        TTF_Quit();
        SDL_Quit();
        return 1;
    }

    SDL_Cursor* blankCursor = nullptr;
    if (noMouseMode) {
        // Turn mouse completely off and make cursor invisible in fullscreen mode
        SDL_EventState(SDL_MOUSEMOTION, SDL_IGNORE);
        SDL_EventState(SDL_MOUSEBUTTONDOWN, SDL_IGNORE);
        SDL_EventState(SDL_MOUSEBUTTONUP, SDL_IGNORE);
        SDL_EventState(SDL_MOUSEWHEEL, SDL_IGNORE);

        Uint8 blankData[1] = {0};
        Uint8 blankMask[1] = {0};
        blankCursor = SDL_CreateCursor(blankData, blankMask, 8, 1, 0, 0);
        if (blankCursor) {
            SDL_SetCursor(blankCursor);
        }
    }

    SDL_ShowCursor(SDL_DISABLE);
    SDL_StartTextInput();

    int actualW = dispW;
    int actualH = dispH;
    SDL_GetWindowSize(window, &actualW, &actualH);

    if (noMouseMode) {
        SDL_WarpMouseInWindow(window, actualW > 1 ? actualW - 1 : 0, actualH > 1 ? actualH - 1 : 0);
    }

    {
        tvos::Renderer renderer(window, actualW, actualH);
        tvos::TVOSApp app(renderer);

        Uint64 prevTicks = SDL_GetPerformanceCounter();
        const double freq = static_cast<double>(SDL_GetPerformanceFrequency());

        while (!app.shouldQuit()) {
            SDL_Event ev;
            while (SDL_PollEvent(&ev)) {
                // Fullscreen launcher enforcement: ignore window close / SDL_QUIT;
                // exit only via Settings -> System -> Close app.
                if (ev.type == SDL_QUIT) {
                    continue;
                }
                if (noMouseMode && ev.type == SDL_WINDOWEVENT &&
                    (ev.window.event == SDL_WINDOWEVENT_FOCUS_GAINED ||
                     ev.window.event == SDL_WINDOWEVENT_ENTER ||
                     ev.window.event == SDL_WINDOWEVENT_SIZE_CHANGED)) {
                    SDL_ShowCursor(SDL_DISABLE);
                    if (blankCursor) SDL_SetCursor(blankCursor);
                    SDL_GetWindowSize(window, &actualW, &actualH);
                    SDL_WarpMouseInWindow(window, actualW > 1 ? actualW - 1 : 0, actualH > 1 ? actualH - 1 : 0);
                }
                app.handleEvent(ev);
            }

            if (tvos::platform::pollBrowserCloseBridge()) {
                SDL_RaiseWindow(window);
                if (noMouseMode) {
                    SDL_ShowCursor(SDL_DISABLE);
                    if (blankCursor) SDL_SetCursor(blankCursor);
                    SDL_GetWindowSize(window, &actualW, &actualH);
                    SDL_WarpMouseInWindow(window, actualW > 1 ? actualW - 1 : 0, actualH > 1 ? actualH - 1 : 0);
                }
            }

            Uint64 nowTicks = SDL_GetPerformanceCounter();
            float dt = static_cast<float>(static_cast<double>(nowTicks - prevTicks) / freq);
            prevTicks = nowTicks;
            if (dt > 0.1f) dt = 0.1f;

            app.update(dt);
            app.render();

            SDL_Delay(14);
        }
    }

    SDL_StopTextInput();
    if (blankCursor) {
        SDL_FreeCursor(blankCursor);
    }
    SDL_DestroyWindow(window);
    TTF_Quit();
    SDL_Quit();
    return 0;
}

#ifdef _WIN32
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    return main(__argc, __argv);
}
#endif
