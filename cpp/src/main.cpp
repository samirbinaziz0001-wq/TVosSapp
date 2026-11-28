#define SDL_MAIN_HANDLED

#include "renderer.hpp"
#include "tv_os_app.hpp"

#include <SDL.h>
#include <SDL_image.h>
#include <SDL_ttf.h>
#include <cstdio>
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

    int imgFlags = IMG_INIT_PNG | IMG_INIT_JPG | IMG_INIT_WEBP;
    IMG_Init(imgFlags);

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0");

    // Get desktop display dimensions and open strictly in Full-Screen mode by default
    SDL_DisplayMode dm{};
    int dispW = 1920;
    int dispH = 1080;
    if (SDL_GetDesktopDisplayMode(0, &dm) == 0 && dm.w > 0 && dm.h > 0) {
        dispW = dm.w;
        dispH = dm.h;
    }

    SDL_Window* window = SDL_CreateWindow(
        "TVosSapp",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        dispW,
        dispH,
        SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_ALLOW_HIGHDPI
    );

    if (!window) {
        std::cerr << "SDL_CreateWindow failed: " << SDL_GetError() << "\n";
        IMG_Quit();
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
                // Fullscreen launcher rule: ignore window close / SDL_QUIT;
                // user closes only via Settings -> System -> Close app.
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
    IMG_Quit();
    TTF_Quit();
    SDL_Quit();
    return 0;
}
