#ifndef SDL_MAIN_HANDLED
#define SDL_MAIN_HANDLED
#endif

#include "renderer.hpp"
#include "tv_os_app.hpp"

#include <SDL.h>
#include <SDL_ttf.h>
#include <cstdlib>
#include <iostream>

#ifdef _WIN32
#include <windows.h>
#endif

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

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
        "TV OS",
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

    SDL_ShowCursor(SDL_DISABLE);
    SDL_StartTextInput();

    int actualW = dispW;
    int actualH = dispH;
    SDL_GetWindowSize(window, &actualW, &actualH);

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
                app.handleEvent(ev);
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
