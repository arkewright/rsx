#include <pch.h>
#include <core/filehandling/load.h>
#include <core/filehandling/export.h>
#include <core/utils/cli_parser.h>
#include <core/filehandling/validation.h>
#include <future>

#if !defined(BUILD_NOGUI)
#include <SDL3/SDL.h>
#endif

extern CBufferManager g_BufferManager;

extern std::atomic<bool> inJobAction;

typedef void(HandleFileLoadCallback_t)(const CCommandLine* const);

typedef std::array<std::vector<std::string>, CAsset::ContainerType::_COUNT> PathExtensionArray_t;

void GroupPathByExtension(PathExtensionArray_t* pathsByExtension, const std::filesystem::path& path)
{
    const std::string extension = path.extension().string();

    if (extension == ".rpak")
        (*pathsByExtension)[CAsset::ContainerType::PAK].emplace_back(path.string());
    else if (extension == ".mbnk")
        (*pathsByExtension)[CAsset::ContainerType::AUDIO].emplace_back(path.string());
    else if (extension == ".mdl")
        (*pathsByExtension)[CAsset::ContainerType::MDL].emplace_back(path.string());
    else if (extension == ".bpk")
        (*pathsByExtension)[CAsset::ContainerType::BP_PAK].emplace_back(path.string());
    else if (extension == ".vpk")
        (*pathsByExtension)[CAsset::ContainerType::VPK].emplace_back(path.string());
}

// Update "load asset type" settings for all type bindings according to whether they are specified in the --loadwhitelist param
static void CLI_HandleAssetTypeWhitelist(const CCommandLine* const cli)
{
    if (!cli)
        return;

    if (!IS_NOGUI(cli))
        return;

    if(!cli->HasParam("--loadwhitelist"))
    {
        for (auto& [fourCC, binding] : g_assetData.m_assetTypeBindings)
        {
            binding._loadAssetType = true;
        }
    }
    else
    {
        const std::unordered_set<uint32_t> filterTypes = CLI_GetCommaSeparatedAssetTypes(cli, "--loadwhitelist");

        for (auto& [fourCC, binding] : g_assetData.m_assetTypeBindings)
        {
            binding._loadAssetType = filterTypes.contains(fourCC);
        }
    }

}

static void HandleFileLoad(const std::vector<std::string>& filePaths, HandleFileLoadCallback_t cb = nullptr, const CCommandLine* const cli = nullptr)
{
    PathExtensionArray_t pathsByExtension;

    for (auto& path : filePaths)
    {
        std::filesystem::path fsPath(path);

        // If the path is a directory, try to load all paks in the directory
        if (std::filesystem::is_directory(path))
        {
            for (const auto& dirEntry : std::filesystem::directory_iterator(fsPath))
            {
                if(dirEntry.is_regular_file())
                    GroupPathByExtension(&pathsByExtension, dirEntry.path());
            }
        }
        else GroupPathByExtension(&pathsByExtension, fsPath);
    }

    CLI_HandleAssetTypeWhitelist(cli);

    g_assetData.m_validate = cli && cli->HasParam("-validate");
    g_assetData.m_validateAssetLoading = cli && cli->HasParam("-validateload");

    for (uint32_t i = 0; i < CAsset::ContainerType::_COUNT; ++i)
    {
        // [rika]: we should skip a function if we don't have files for it
        if (pathsByExtension[i].empty())
            continue;

        switch (i)
        {
        case CAsset::ContainerType::PAK:
            HandlePakLoad(pathsByExtension[i]);
            break;
        case CAsset::ContainerType::AUDIO:
            HandleMBNKLoad(pathsByExtension[i]);
            break;
        case CAsset::ContainerType::MDL:
            HandleMDLLoad(pathsByExtension[i]);
            break;
        case CAsset::ContainerType::BP_PAK:
            HandleBPKLoad(pathsByExtension[i]);
            break;
        case CAsset::ContainerType::VPK:
            HandleVPKLoad(pathsByExtension[i]);
            break;
        }
    }

    g_assetData.m_doneLoad = true;
    
    // Only run post-load if we are running with GUI, or if CLI has requested the export of some assets
    if(!cli || !IS_NOGUI(cli) || cli->HasParam("-export"))
        g_assetData.ProcessAssetsPostLoad();

    // This callback is only really needed for CLI, since users aren't able to access the assets before postloading anyway
    if (IS_NOGUI(cli))
    {
        if (cb && cli)
            cb(cli);
    }
}

bool FilterAssetsByType_CommandLine(
    const CCommandLine* const cli,
    const std::vector<CGlobalAssetData::AssetLookup_t>& assetsIn,
    std::vector<CGlobalAssetData::AssetLookup_t>& assetsOut)
{
    std::unordered_set<uint32_t> filterTypes = CLI_GetCommaSeparatedAssetTypes(cli, "--exporttypes");
    if (filterTypes.size() != 0)
    {
        printf("\nEXPORT: Filtering assets for export using type string \"%s\" (%lld valid type%s)\n", cli->GetParamValue("--exporttypes"), filterTypes.size(), filterTypes.size() == 1 ? "" : "s");

        for (auto& it : assetsIn)
        {
            bool addedToFilter = false;
            for (const uint32_t type : filterTypes)
            {
                if (it.m_asset->GetAssetType() == type)
                {
                    addedToFilter = true;
                    break;
                }
            }

            if (addedToFilter)
                assetsOut.push_back(it);
        }

        return true;
    }

    return false;
}

bool FilterAssetsByNames_CommandLine(
    const CCommandLine* const cli,
    const std::vector<CGlobalAssetData::AssetLookup_t>& assetsIn,
    std::vector<CGlobalAssetData::AssetLookup_t>& assetsOut)
{
    const char* const filterString = cli->GetParamValue("--exportfilter");

    TextFilter nameFilter = {};
    GetTextFilterForExport(filterString, &nameFilter);

    if (!assetsIn.empty() && nameFilter.IsActive())
    {
        assetsOut.clear();

        for (auto& it : assetsIn)
        {
            const std::string& assetName = it.m_asset->GetAssetName();

            if (nameFilter.PassFilter(assetName.c_str()))
                assetsOut.push_back(it);
            else
            {
                const char* const inputText = nameFilter.inputBuf.c_str();
                const size_t inputLen = nameFilter.inputBuf.size();

                char* end;
                const uint64_t guid = strtoull(inputText, &end, 0);

                if (end == &inputText[inputLen])
                {
                    if (guid == RTech::StringToGuid(assetName.c_str()))
                        assetsOut.push_back(it);
                }
            }
        }

        return true;
    }

    return false;
}


void OnCLILoadComplete(const CCommandLine* const cli)
{
    // Hold this thread until asset loading is done on the newly spawned threads
    while (true)
    {
        // If we are exporting, wait until post load. Otherwise only wait until load is done
        if (g_assetData.m_donePostLoad || (!cli->HasParam("-export") && g_assetData.m_doneLoad))
            break;
    }

    if (cli->HasParam("-validate"))
    {
        ValidateLoadedPakFiles();
    }
    else if (cli->HasParam("-export"))
    {
        std::vector<CGlobalAssetData::AssetLookup_t>& assets = g_assetData.v_assets;
        std::vector<CGlobalAssetData::AssetLookup_t> filteredAssets;

        if (FilterAssetsByType_CommandLine(cli, assets, filteredAssets))
            assets = filteredAssets;

        if (FilterAssetsByNames_CommandLine(cli, assets, filteredAssets))
            assets = filteredAssets;

        if (!assets.empty())
            CThread(HandleExportAllPakAssets, &assets, g_rsxSettings.exportAssetDeps).join();
        else
            Log("No assets to export!\n");
    }

    if (const char* const listPathStr = cli->GetParamValue("--list"))
    {
        std::ofstream ofs(listPathStr, std::ios::out | std::ios::binary);

        const char* const listFormat = cli->GetParamValue("--listformat");

        if (!listFormat || !_stricmp(listFormat, "txt"))
            ExportAssetListTXTToFileStream(&g_assetData.v_assets, &ofs);
        else if (!_stricmp(listFormat, "csv"))
            ExportAssetListCSVToFileStream(&g_assetData.v_assets, &ofs);
    }

    // Writes a file containing info about each asset's dependencies to the provided file path
    if (const char* const depFilePath = cli->GetParamValue("--depfilepath"))
    {
        std::ofstream ofs(depFilePath, std::ios::out | std::ios::binary);

        const char* depFileFormat = cli->GetParamValue("--depfileformat");

        if (!depFileFormat || !_stricmp(depFileFormat, "adjlist"))
            ExportDependenciesToFileStream_AdjList(&g_assetData.v_assets, &ofs);
    }
}

void HandleLoadFromCommandLine(const CCommandLine* const cli)
{
    std::vector<std::string> filePaths;

    for (uint32_t i = cli->GetFirstNonFlagArgIdx(); i < cli->GetArgC(); ++i) // we skip 0 since its selfpath
    {
        std::filesystem::path path = std::filesystem::path(cli->GetParamValue(i));

        if (std::filesystem::exists(path))
        {
            filePaths.emplace_back(path.string());
        }
    }


    CThread thread = CThread([](const std::vector<std::string>& filePaths, const CCommandLine* const cli)
        {
            inJobAction = true;
            HandleFileLoad(filePaths, OnCLILoadComplete, cli);
            inJobAction = false;
        }, filePaths, cli);

    // If this gets detached when running without the usual windows msg loop to hold up main thread, the main thread will exit
    // and clean up static vars before the other threads have finished execution. This will cause a crash when accessing anything static
    // such as s_AssetTypePaths in pakfile's ProcessAssets
    if (IS_NOGUI(cli))
        thread.join();
    else
        thread.detach();
}

namespace
{
#if !defined(BUILD_NOGUI)
struct OpenDialogContext
{
    RSXWindow window{nullptr};
    std::promise<std::pair<bool, std::vector<std::string>>> promise;
};

static constexpr SDL_DialogFileFilter kRsxOpenFilters[] = {
    {"reSource Asset Files (*.rpak, *.mbnk, *.mdl, *.bpk, *.vpk)", "rpak;mbnk;mdl;bpk;vpk"},
    {"All Files", "*"},
};

void SDLCALL OnSDLOpenDialogFinished(void *userdata, char const *const *filelist, int)
{
    auto *ctx = static_cast<OpenDialogContext *>(userdata);
    if (filelist == nullptr)
    {
        ctx->promise.set_value({false, {}});
        return;
    }
    std::vector<std::string> selected;
    for (char const *const *it = filelist; *it != nullptr; ++it)
    {
        selected.emplace_back(*it);
    }
    ctx->promise.set_value({true, std::move(selected)});
}

void SDLCALL TriggerSDLOpenDialogOnMain(void *userdata)
{
    auto *ctx = static_cast<OpenDialogContext *>(userdata);
    SDL_ShowOpenFileDialog(
        &OnSDLOpenDialogFinished,
        ctx,
        ctx->window,
        kRsxOpenFilters,
        static_cast<int>(std::size(kRsxOpenFilters)),
        nullptr,
        true);
}

std::vector<std::string> RunZenityOpenFallback()
{
    std::vector<std::string> results;
    FILE *pipe = ::popen(
        "zenity --file-selection --multiple --separator='\n' --title='Open reSource Asset Files' "
        "--file-filter='reSource Asset Files (*.rpak, *.mbnk, *.mdl, *.bpk, *_dir.vpk) | *.rpak *.RPAK *.mbnk *.MBNK *.mdl *.MDL *.bpk *.BPK *_dir.vpk *_DIR.VPK' "
        "--file-filter='All Files | *' 2>/dev/null",
        "r");
    if (pipe == nullptr)
        return results;

    char lineBuf[4096];
    while (std::fgets(lineBuf, sizeof(lineBuf), pipe) != nullptr)
    {
        std::string line{lineBuf};
        while (not line.empty() and (line.back() == '\n' or line.back() == '\r'))
            line.pop_back();
        if (not line.empty())
            results.push_back(std::move(line));
    }
    ::pclose(pipe);
    return results;
}
#endif
} // namespace

void HandleOpenFileDialog(const RSXWindow windowHandle)
{
    inJobAction = true;

    std::vector<std::string> filePaths;

    if (char const *mockPaths = std::getenv("RSX_OPEN_DIALOG_PATHS"); mockPaths and mockPaths[0] != '\0')
    {
        std::istringstream ss(mockPaths);
        for (std::string item; std::getline(ss, item, ':');)
        {
            if (not item.empty())
                filePaths.push_back(std::move(item));
        }
    }
#if !defined(BUILD_NOGUI)
    else
    {
        OpenDialogContext ctx{.window = windowHandle, .promise = {}};
        auto fut = ctx.promise.get_future();
        if (SDL_RunOnMainThread(&TriggerSDLOpenDialogOnMain, &ctx, true))
        {
            auto [ok, chosen] = fut.get();
            if (ok)
                filePaths = std::move(chosen);
            else
                filePaths = RunZenityOpenFallback();
        }
        else
        {
            filePaths = RunZenityOpenFallback();
        }
    }
#else
    UNUSED(windowHandle);
#endif

    if (not filePaths.empty())
    {
        HandleFileLoad(filePaths);
    }

    inJobAction = false;
}

void Bridge_HandleLoad(std::vector<std::string> filePaths)
{
    inJobAction = true;
    HandleFileLoad(filePaths);
    inJobAction = false;
}