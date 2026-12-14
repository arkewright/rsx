#include <pch.h>
#include <core/filehandling/export.h>
#include <core/render/dx.h>
#include <future>

#if !defined(BUILD_NOGUI)
#include <SDL3/SDL.h>
#endif

extern CBufferManager g_BufferManager;

void ExportAssetListCSVToFileStream(std::vector<CGlobalAssetData::AssetLookup_t>* assets, std::ofstream* ofs)
{
    *ofs << "type,guid,file_name,asset_name\n";
    for (size_t i = 0; i < assets->size(); ++i)
    {
        const CGlobalAssetData::AssetLookup_t& it = assets->at(i);

        *ofs << fourCCToString(it.m_asset->GetAssetType(), true) << "," << std::hex << it.m_guid << "," << it.m_asset->GetContainerFileName() << "," << it.m_asset->GetAssetName();
        
        if(i != assets->size()-1)
            *ofs << "\n";
    }
}

void ExportAssetListTXTToFileStream(std::vector<CGlobalAssetData::AssetLookup_t>* assets, std::ofstream* ofs)
{
    for (size_t i = 0; i < assets->size(); ++i)
    {
        const CGlobalAssetData::AssetLookup_t& it = assets->at(i);

        *ofs << it.m_asset->GetAssetName();

        if (i != assets->size() - 1)
            *ofs << "\n";
    }
}

void ExportDependenciesToFileStream_AdjList(std::vector<CGlobalAssetData::AssetLookup_t>* assets, std::ofstream* ofs)
{
    Log("DEPS: Writing dependencies as an adjacency list for %lld assets\n", assets->size());
    for (size_t i = 0; i < assets->size(); ++i)
    {
        const CGlobalAssetData::AssetLookup_t& it = assets->at(i);

        // For now this is only usable on rpaks
        if (it.m_asset->GetAssetContainerType() != CAssetContainer::ContainerType::PAK)
            continue;

        *ofs << it.m_asset->GetAssetName();

        CPakAsset* pakAsset = reinterpret_cast<CPakAsset*>(it.m_asset);

        std::vector<AssetGuid_t> dependencies;
        pakAsset->getDependencies(dependencies);

        for (size_t depIdx = 0; depIdx < dependencies.size(); ++depIdx)
        {
            const AssetGuid_t depGuid = dependencies[depIdx];

            CAsset* depAsset = g_assetData.FindAssetByGUID<CPakAsset>(depGuid.guid);

            if (depAsset)
                *ofs << "," << depAsset->GetAssetName();
            else
                *ofs << "," << std::format("{:016X}*", depGuid.guid);
        }

        if (i != assets->size() - 1)
            *ofs << "\n";
    }
}

void HandleListExportPakAssets(const RSXWindow handle, std::vector<CGlobalAssetData::AssetLookup_t>* assets)
{
    std::vector<std::string> assetNames(assets->size());
    size_t i = 0;
    for (auto& it : *assets)
    {
        assetNames.at(i) = it.m_asset->GetAssetName(); 
        i++;
    }

    HandleListExport(handle, assetNames);
}

namespace
{
#if !defined(BUILD_NOGUI)
struct SaveDialogContext
{
    RSXWindow window{nullptr};
    std::promise<std::pair<bool, std::string>> promise;
};

static constexpr SDL_DialogFileFilter kRsxSaveTxtFilters[] = {
    {"Text File (*.txt)", "txt"},
    {"All Files", "*"},
};

void SDLCALL OnSDLSaveDialogFinished(void *userdata, char const *const *filelist, int)
{
    auto *ctx = static_cast<SaveDialogContext *>(userdata);
    if (filelist == nullptr)
    {
        ctx->promise.set_value({false, {}});
        return;
    }
    if (*filelist == nullptr)
    {
        ctx->promise.set_value({true, {}});
        return;
    }
    ctx->promise.set_value({true, std::string{*filelist}});
}

void SDLCALL TriggerSDLSaveDialogOnMain(void *userdata)
{
    auto *ctx = static_cast<SaveDialogContext *>(userdata);
    SDL_ShowSaveFileDialog(
        &OnSDLSaveDialogFinished,
        ctx,
        ctx->window,
        kRsxSaveTxtFilters,
        static_cast<int>(std::size(kRsxSaveTxtFilters)),
        "asset_list.txt");
}

std::string RunZenitySaveFallback()
{
    FILE *pipe = ::popen(
        "zenity --file-selection --save --confirm-overwrite --filename='asset_list.txt' "
        "--title='Save Asset List' --file-filter='Text File (*.txt) | *.txt' 2>/dev/null",
        "r");
    if (pipe == nullptr)
        return {};
    char lineBuf[4096];
    std::string out;
    if (std::fgets(lineBuf, sizeof(lineBuf), pipe) != nullptr)
    {
        out = lineBuf;
        while (not out.empty() and (out.back() == '\n' or out.back() == '\r'))
            out.pop_back();
    }
    ::pclose(pipe);
    return out;
}
#endif
} // namespace

void HandleListExport(const RSXWindow handle, const std::vector<std::string>& listElements)
{
    std::string listPath;
    if (char const *mockSavePath = std::getenv("RSX_SAVE_DIALOG_PATH"); mockSavePath and mockSavePath[0] != '\0')
    {
        listPath = mockSavePath;
    }
#if !defined(BUILD_NOGUI)
    else
    {
        SaveDialogContext ctx{.window = handle, .promise = {}};
        auto fut = ctx.promise.get_future();
        if (SDL_RunOnMainThread(&TriggerSDLSaveDialogOnMain, &ctx, true))
        {
            auto [ok, chosen] = fut.get();
            listPath = ok ? std::move(chosen) : RunZenitySaveFallback();
        }
        else
        {
            listPath = RunZenitySaveFallback();
        }
    }
#else
    UNUSED(handle);
#endif

    if (not listPath.empty())
    {
        std::ofstream ofs(listPath, std::ios::out);
        for (auto const &str : listElements)
        {
            ofs << str << "\n";
        }
        ofs.close();
    }
}