#include <pch.h>
#include <core/window.h>
#include <png.h>

#if !defined(BUILD_NOGUI)
#include <SDL3/SDL.h>
#endif

namespace
{
#if !defined(BUILD_NOGUI)
SDL_Window *g_mainWindow = nullptr;
SDL_GLContext g_mainGlContext = nullptr;

void TryLoadWindowIconFromIco(SDL_Window *window)
{
    std::error_code ec;
    std::vector<std::filesystem::path> candidates = {
        "resources/icon.ico",
        "src/resources/icon.ico",
    };
    if (auto exePath = std::filesystem::read_symlink("/proc/self/exe", ec); not ec)
    {
        auto const dir = exePath.parent_path();
        candidates.push_back(dir / "resources/icon.ico");
        candidates.push_back(dir / "../src/resources/icon.ico");
        candidates.push_back(dir / "../../src/resources/icon.ico");
    }

    std::filesystem::path icoPath;
    for (auto const &c : candidates)
    {
        if (std::filesystem::exists(c, ec))
        {
            icoPath = c;
            break;
        }
    }
    if (icoPath.empty())
        return;

    std::ifstream ifs(icoPath, std::ios::binary);
    if (not ifs.is_open())
        return;
    std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
    if (bytes.size() < 22u)
        return;

    std::uint32_t imgSize = 0u;
    std::uint32_t imgOffset = 0u;
    std::memcpy(&imgSize, bytes.data() + 14, 4);
    std::memcpy(&imgOffset, bytes.data() + 18, 4);
    if (imgOffset + imgSize > bytes.size() or imgSize < 8u)
        return;

    static constexpr std::uint8_t kPngSig[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    if (std::memcmp(bytes.data() + imgOffset, kPngSig, 8) != 0)
        return;

    png_image image{};
    image.version = PNG_IMAGE_VERSION;
    if (png_image_begin_read_from_memory(&image, bytes.data() + imgOffset, imgSize) == 0)
        return;

    image.format = PNG_FORMAT_RGBA;
    std::vector<std::uint8_t> rgba(PNG_IMAGE_SIZE(image));
    if (png_image_finish_read(&image, nullptr, rgba.data(), 0, nullptr) != 0)
    {
        if (SDL_Surface *surf = SDL_CreateSurfaceFrom(
                static_cast<int>(image.width),
                static_cast<int>(image.height),
                SDL_PIXELFORMAT_RGBA32,
                rgba.data(),
                static_cast<int>(image.width * 4u)))
        {
            SDL_SetWindowIcon(window, surf);
            SDL_DestroySurface(surf);
        }
    }
    png_image_free(&image);
}
#endif
} // namespace

const POINT GetCenterOfNearestScreen(const POINT& windowSize)
{
    UNUSED(windowSize);
    return POINT{0, 0};
}

const HMONITOR GetNearestMonitorFromWindowHandle(const RSXWindow)
{
    return reinterpret_cast<HMONITOR>(static_cast<std::uintptr_t>(1u));
}

const RSXWindow SetupWindow()
{
#if !defined(BUILD_NOGUI)
    if (not SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS))
    {
        Log("** SDL_Init failed: %s\n", SDL_GetError());
        return nullptr;
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 5);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);

    SDL_WindowFlags const winFlags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN;
    g_mainWindow = SDL_CreateWindow("reSource Xtractor", 1336, 768, winFlags);
    if (g_mainWindow == nullptr)
    {
        Log("** SDL_CreateWindow failed: %s\n", SDL_GetError());
        return nullptr;
    }

    SDL_SetWindowPosition(g_mainWindow, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    TryLoadWindowIconFromIco(g_mainWindow);

    g_mainGlContext = SDL_GL_CreateContext(g_mainWindow);
    if (g_mainGlContext == nullptr)
    {
        Log("** SDL_GL_CreateContext (4.5 Core) failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(g_mainWindow);
        g_mainWindow = nullptr;
        return nullptr;
    }

    SDL_GL_MakeCurrent(g_mainWindow, g_mainGlContext);
    SDL_GL_SetSwapInterval(1);

    return g_mainWindow;
#else
    return nullptr;
#endif
}

void* GetMainGLContext()
{
#if !defined(BUILD_NOGUI)
    return g_mainGlContext;
#else
    return nullptr;
#endif
}

void ShutdownWindow()
{
#if !defined(BUILD_NOGUI)
    if (g_mainGlContext != nullptr)
    {
        SDL_GL_DestroyContext(g_mainGlContext);
        g_mainGlContext = nullptr;
    }
    if (g_mainWindow != nullptr)
    {
        SDL_DestroyWindow(g_mainWindow);
        g_mainWindow = nullptr;
    }
    SDL_Quit();
#endif
}
