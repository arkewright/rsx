#include <pch.h>
#include <core/splash.h>

#if defined(SPLASHSCREEN) && !defined(BUILD_NOGUI)
#include <SDL3/SDL.h>

void DrawSplashScreen()
{
    if (not SDL_Init(SDL_INIT_VIDEO))
        return;

    SDL_Window *splash = SDL_CreateWindow("reSource Xtractor Loading...", 706, 427, SDL_WINDOW_BORDERLESS);
    if (splash == nullptr)
        return;

    SDL_SetWindowPosition(splash, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    SDL_Renderer *renderer = SDL_CreateRenderer(splash, nullptr);
    SDL_Texture *tex = nullptr;

    std::error_code ec;
    std::filesystem::path bmpPath{"resources/splashimage.bmp"};
    if (not std::filesystem::exists(bmpPath, ec))
        bmpPath = "src/resources/splashimage.bmp";

    if (renderer != nullptr and std::filesystem::exists(bmpPath, ec))
    {
        if (SDL_Surface *surf = SDL_LoadBMP(bmpPath.string().c_str()))
        {
            tex = SDL_CreateTextureFromSurface(renderer, surf);
            SDL_DestroySurface(surf);
        }
    }

    auto const deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(2000);
    while (std::chrono::steady_clock::now() < deadline)
    {
        SDL_Event ev{};
        while (SDL_PollEvent(&ev))
        {
            if (ev.type == SDL_EVENT_QUIT)
                break;
        }
        if (renderer != nullptr)
        {
            SDL_SetRenderDrawColor(renderer, 18, 18, 28, 255);
            SDL_RenderClear(renderer);
            if (tex != nullptr)
                SDL_RenderTexture(renderer, tex, nullptr, nullptr);
            SDL_RenderPresent(renderer);
        }
        SDL_Delay(16);
    }

    if (tex != nullptr)
        SDL_DestroyTexture(tex);
    if (renderer != nullptr)
        SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(splash);
}
#elif defined(SPLASHSCREEN)
void DrawSplashScreen() {}
#endif
