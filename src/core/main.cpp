#include <pch.h>
#include <core/crashhandler.h>

#include <thirdparty/imgui/imgui.h>
#if !defined(BUILD_NOGUI)
#include <thirdparty/imgui/backends/imgui_impl_sdl3.h>
#include <thirdparty/imgui/backends/imgui_impl_opengl3.h>
#include <SDL3/SDL.h>
#endif

#include <thirdparty/imgui/misc/imgui_utility.h>

#include <core/render/dx.h>
#include <core/input/input.h>
#include <core/cache/cachedb.h>
#include <core/utils/cli_parser.h>
#include <core/utils/exportsettings.h>
#include <core/filehandling/load.h>

#include <core/splash.h>
#include <core/window.h>
#include <core/render.h>
#include <clocale>
#include <iostream>
#include <game/rtech/utils/bsp/bspflags.h>
#include "version.h"
#include "update/update.h"
#include <game/asset.h>
#include <core/logging/logger.h>
#include "bridge/bridge.h"
#include <implot/implot.h>

extern std::atomic<bool> inJobAction;
extern void ClearLoadState();

CDXParentHandler* g_dxHandler = nullptr;
std::atomic<uint32_t> g_maxConcurrentThreadCount = 1u;

CBufferManager g_BufferManager;

static void RegisterAssetTypeBindings(const CCommandLine* const cli)
{
    UNUSED(cli);

    extern void InitModelAssetType();
    extern void InitAnimRigAssetType();
    extern void InitAnimSeqAssetType();
    extern void InitAnimSeqDataAssetType();
    extern void InitAnimRecordingAssetType();

    extern void InitSourceModelAssetType();
    extern void InitSourceSequenceAssetType();

    extern void InitMaterialAssetType();
    extern void InitMaterialSnapshotAssetType();
    extern void InitTextureAssetType();
    extern void InitTextureAnimationAssetType();
    extern void InitTextureListAssetType();
    extern void InitUIImageAtlasAssetType();
    extern void InitUIImageAssetType();
    extern void InitUIFontAtlasAssetType();

    extern void InitEffectAssetType();
    extern void InitParticleScriptAssetType();

    extern void InitShaderAssetType();
    extern void InitShaderSetAssetType();

    extern void InitUIAssetType();
    extern void InitLcdScreenEffectAssetType();
    extern void InitRTKAssetType();

    extern void InitPatchMasterAssetType();

    extern void InitDatatableAssetType();
    extern void InitSettingsAssetType();
    extern void InitSettingsLayoutAssetType();
    extern void InitRSONAssetType();
    extern void InitSubtitlesAsset();
    extern void InitLoclAssetType();

    extern void InitODLAssetType();

    extern void InitWrapAssetType();
    extern void InitWeaponDefinitionAssetType();
    extern void InitImpactAssetType();

    extern void InitMapAssetType();

    extern void InitAudioSourceAssetType();
    extern void InitAudioEventAssetType();

    extern void InitBluepointWrappedFileAssetType();
    extern void InitCubeAssetType();
    extern void InitVPKFileAssetType();

    InitModelAssetType();
    InitAnimRigAssetType();
    InitAnimSeqAssetType();
    InitAnimSeqDataAssetType();
    InitAnimRecordingAssetType();

    InitSourceModelAssetType();
    InitSourceSequenceAssetType();

    InitMaterialAssetType();
    InitMaterialSnapshotAssetType();

    InitTextureAssetType();
    InitTextureAnimationAssetType();
    InitTextureListAssetType();
    InitUIImageAtlasAssetType();
    InitUIImageAssetType();
    InitUIFontAtlasAssetType();

    InitEffectAssetType();
    InitParticleScriptAssetType();

    InitShaderAssetType();
    InitShaderSetAssetType();

    InitUIAssetType();
    InitLcdScreenEffectAssetType();
    InitRTKAssetType();

    InitPatchMasterAssetType();

    InitDatatableAssetType();
    InitSettingsAssetType();
    InitSettingsLayoutAssetType();
    InitRSONAssetType();
    InitSubtitlesAsset();
    InitLoclAssetType();

    InitODLAssetType();

    InitWrapAssetType();
    InitWeaponDefinitionAssetType();
    InitImpactAssetType();

    InitMapAssetType();

    InitAudioSourceAssetType();
    InitAudioEventAssetType();

    InitBluepointWrappedFileAssetType();
    InitCubeAssetType();
    InitVPKFileAssetType();

#if defined(DEBUG_NO_ASEQ_POSTLOAD)
    g_assetData.Log_Warning(nullptr, "Built with DEBUG_NO_ASEQ_POSTLOAD. Animation Sequence (aseq) assets will not work properly!");
    printf("\n");
#endif
}

void RunWindowMsgLoop()
{
#if !defined(BUILD_NOGUI)
    bool quit = false;
    RSXWindow const mainWnd = g_dxHandler->GetWindowHandle();
    SDL_WindowID const mainWindowId = mainWnd ? SDL_GetWindowID(mainWnd) : 0u;
    std::vector<std::string> droppedFiles;

    while (!quit)
    {
        SDL_Event event{};
        while (SDL_PollEvent(&event))
        {
            ImGui_ImplSDL3_ProcessEvent(&event);
            g_pInput->ProcessSDLEvent(event);

            if (event.type == SDL_EVENT_QUIT)
            {
                quit = true;
            }
            else if (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && event.window.windowID == mainWindowId)
            {
                quit = true;
            }
            else if ((event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED || event.type == SDL_EVENT_WINDOW_RESIZED)
                && event.window.windowID == mainWindowId)
            {
                if (event.window.data1 > 0 && event.window.data2 > 0)
                {
                    g_dxHandler->HandleResize(
                        static_cast<uint16_t>(event.window.data1),
                        static_cast<uint16_t>(event.window.data2));
                }
            }
            else if (event.type == SDL_EVENT_DROP_BEGIN)
            {
                droppedFiles.clear();
            }
            else if (event.type == SDL_EVENT_DROP_FILE && event.drop.data != nullptr)
            {
                droppedFiles.emplace_back(event.drop.data);
            }
            else if (event.type == SDL_EVENT_DROP_COMPLETE && !droppedFiles.empty() && !inJobAction)
            {
                std::vector<std::string> toLoad = std::move(droppedFiles);
                droppedFiles.clear();
                std::lock_guard lock(g_assetData.m_uiMutex);
                ClearLoadState();
                CThread(Bridge_HandleLoad, std::move(toLoad)).detach();
            }
        }
        if (quit)
            break;

        if (mainWnd && (SDL_GetWindowFlags(mainWnd) & SDL_WINDOW_MINIMIZED) != 0)
        {
            SDL_Delay(16);
            continue;
        }

        HandleRenderFrame();
    }
#endif
}

int main(int argc, char* argv[])
{
    std::setlocale(LC_CTYPE, "");

    CCommandLine cli(argc, argv);

#ifdef EXCEPTION_HANDLER
    g_CrashHandler.Init();
#endif

    g_rsxSettings.SetDefaultValues(&cli);

    g_maxConcurrentThreadCount = CThread::GetConCurrentThreads();

    g_cacheDBManager.LoadFromFile((std::filesystem::current_path() / RSX_CACHE_DB_FILENAME).string());

    RegisterAssetTypeBindings(&cli);

    if (!IS_NOGUI(&cli))
    {
#if !defined(BUILD_NOGUI)
#if defined(SPLASHSCREEN)
        DrawSplashScreen();
#endif

        const RSXWindow windowHandle = SetupWindow();
        if (windowHandle == nullptr)
        {
            Log("** Failed to initialize SDL3/OpenGL 4.5 window.\n");
            return EXIT_FAILURE;
        }

        g_dxHandler = new CDXParentHandler(windowHandle);
        if (!g_dxHandler->SetupDeviceD3D())
        {
            assertm(false, _T("Failed to setup OpenGL RHI."));
            ClearLoadState();
    delete g_dxHandler;
            ShutdownWindow();
            return EXIT_FAILURE;
        }

        CUIState& uiState = g_dxHandler->GetUIState();
        uiState.newVersionType = nullptr;

#if !defined(_DEBUG) && !defined(NO_LIBCURL)
        if (!IS_NOGUI(&cli) && UtilsConfig->checkForUpdates && GetLatestGitHubReleaseInformation(&uiState.newVersionReleaseInfo))
        {
            const char* newVersionType = nullptr;
            if ((newVersionType = uiState.newVersionReleaseInfo.GetHighestDifferingVersionNumber()))
            {
                uiState.newVersionType = newVersionType;
                Log("** Found a new %s update: %s\n", newVersionType, uiState.newVersionReleaseInfo.tagName.c_str());
            }
        }
#endif

        g_pInput->Init(windowHandle);
        SDL_ShowWindow(windowHandle);

        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImPlot::CreateContext();
        g_pImGuiHandler->SetStyle();
        g_pImGuiHandler->SetupHandler();

        ImGuiIO& io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard
            | ImGuiConfigFlags_DockingEnable
            | ImGuiConfigFlags_ViewportsEnable;

        GImGui->NavCursorVisible = false;

        ImGui_ImplSDL3_InitForOpenGL(windowHandle, GetMainGLContext());
        ImGui_ImplOpenGL3_Init("#version 450 core");
#endif
    }
    else
    {
        g_dxHandler = new CDXParentHandler(nullptr);
        g_pImGuiHandler->SetNoImGui(true);

        const uint32_t totalThreadCount = CThread::GetConCurrentThreads();

        if (const char* const numParseThreads = cli.GetParamValue("--parsethreads"))
            UtilsConfig->parseThreadCount = clamp(static_cast<uint32_t>(atoi(numParseThreads)), 1u, totalThreadCount);

        if (const char* const numExportThreads = cli.GetParamValue("--exportthreads"))
            UtilsConfig->exportThreadCount = clamp(static_cast<uint32_t>(atoi(numExportThreads)), 1u, totalThreadCount);
    }

    HandleLoadFromCommandLine(&cli);

    if (!IS_NOGUI(&cli))
    {
#if HAS_BRIDGE
        CThread sockThread(Bridge_SetupSocketThread);
        sockThread.detach();
#endif

        RunWindowMsgLoop();
    }

    g_cacheDBManager.SaveToFile((std::filesystem::current_path() / RSX_CACHE_DB_FILENAME).string());

    if (!IS_NOGUI(&cli))
    {
#if !defined(BUILD_NOGUI)
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplSDL3_Shutdown();
        ImPlot::DestroyContext();
        ImGui::DestroyContext();
#endif
    }

    ClearLoadState();
    delete g_dxHandler;
    g_dxHandler = nullptr;

    if (!IS_NOGUI(&cli))
    {
        ShutdownWindow();
    }

    return EXIT_SUCCESS;
}
