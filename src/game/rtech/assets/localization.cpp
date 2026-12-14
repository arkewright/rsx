#include <pch.h>
#include <game/rtech/assets/localization.h>
#include <game/rtech/cpakfile.h>

extern RSXSettings_t g_rsxSettings;

void LoadLocalizationAsset(CAssetContainer* pak, CAsset* asset)
{
    UNUSED(pak);
    CPakAsset* pakAsset = static_cast<CPakAsset*>(asset);

    LocalizationHeader_t* hdr = reinterpret_cast<LocalizationHeader_t*>(pakAsset->header());
    LocalizationAsset* loclAsset = new LocalizationAsset(hdr);

    pakAsset->SetAssetName("localization/" + loclAsset->getName() + ".locl");
    pakAsset->setExtraData(loclAsset);
}

namespace
{
std::string ConvertUtf16LeToUtf8(char16_t const *utf16)
{
    if (utf16 == nullptr)
        return {};

    std::string out;
    for (std::size_t i = 0; utf16[i] != u'\0'; ++i)
    {
        std::uint32_t codepoint = static_cast<std::uint16_t>(utf16[i]);
        if (codepoint >= 0xD800u and codepoint <= 0xDBFFu)
        {
            std::uint32_t const low = static_cast<std::uint16_t>(utf16[i + 1]);
            if (low >= 0xDC00u and low <= 0xDFFFu)
            {
                codepoint = 0x10000u + (((codepoint - 0xD800u) << 10) | (low - 0xDC00u));
                ++i;
            }
            else
            {
                codepoint = 0xFFFDu;
            }
        }
        else if (codepoint >= 0xDC00u and codepoint <= 0xDFFFu)
        {
            codepoint = 0xFFFDu;
        }

        if (codepoint <= 0x7Fu)
        {
            out.push_back(static_cast<char>(codepoint));
        }
        else if (codepoint <= 0x7FFu)
        {
            out.push_back(static_cast<char>(0xC0u | (codepoint >> 6)));
            out.push_back(static_cast<char>(0x80u | (codepoint & 0x3Fu)));
        }
        else if (codepoint <= 0xFFFFu)
        {
            out.push_back(static_cast<char>(0xE0u | (codepoint >> 12)));
            out.push_back(static_cast<char>(0x80u | ((codepoint >> 6) & 0x3Fu)));
            out.push_back(static_cast<char>(0x80u | (codepoint & 0x3Fu)));
        }
        else
        {
            out.push_back(static_cast<char>(0xF0u | (codepoint >> 18)));
            out.push_back(static_cast<char>(0x80u | ((codepoint >> 12) & 0x3Fu)));
            out.push_back(static_cast<char>(0x80u | ((codepoint >> 6) & 0x3Fu)));
            out.push_back(static_cast<char>(0x80u | (codepoint & 0x3Fu)));
        }
    }
    return out;
}
} // namespace

void PostLoadLocalizationAsset(CAssetContainer* pak, CAsset* asset)
{
    UNUSED(pak);
    CPakAsset* pakAsset = static_cast<CPakAsset*>(asset);

    LocalizationAsset* loclAsset = pakAsset->extraData<LocalizationAsset*>();

    // todo: reverse actual locl usage so we can speed this up a bit
    for (size_t i = 0; i < loclAsset->numEntries; ++i)
    {
        const LocalizationEntry_t* const entry = &loclAsset->entries[i];

        if (entry->hash == 0)
            continue;

        std::string multiByteString = ConvertUtf16LeToUtf8(&loclAsset->strings[entry->stringStartIndex]);
        loclAsset->entryMap.insert({ entry->hash, std::move(multiByteString) });
    }
}

static const char* const s_PathPrefixLOCL = s_AssetTypePaths.find(AssetType_t::LOCL)->second;
bool ExportLocalizationAsset(CAsset* const asset, const int setting)
{
    UNUSED(setting);
    CPakAsset* pakAsset = static_cast<CPakAsset*>(asset);

    // Create exported path + asset path.
    std::filesystem::path exportPath = g_rsxSettings.GetExportDirectory();
    const std::filesystem::path localizationPath(asset->GetAssetName());

    // truncate paths?
    if (g_rsxSettings.exportPathsFull)
        exportPath.append(localizationPath.parent_path().string());
    else
        exportPath.append(s_PathPrefixLOCL);

    if (!CreateDirectories(exportPath))
    {
        assertm(false, "Failed to create asset type directory.");
        return false;
    }

    const LocalizationAsset* const loclAsset = pakAsset->extraData<LocalizationAsset*>();

    exportPath.append(loclAsset->fileName);
    exportPath.replace_extension(".locl");

    std::ofstream ofs(exportPath, std::ios::out | std::ios::binary);

    ofs << "\"" << loclAsset->fileName << "\"\n{\n";

    for (auto& it : loclAsset->entryMap)
    {
        ofs << "\t\"" << std::hex << it.first << "\" \"" << EscapeString(it.second).c_str() << "\"\n"; // use the .c_str() function here now so it gets null terminated properly (if there's extra data or it's cut off, there will no longer be a [NUL] character in the file.
    }

    ofs << "}";

    ofs.close();

    return true;
}

void InitLoclAssetType()
{
    AssetTypeBinding_t type =
    {
        .name = "Localization",
        .type = 'lcol',
        .headerAlignment = 8,
        .loadFunc = LoadLocalizationAsset,
        .postLoadFunc = PostLoadLocalizationAsset,
        .previewFunc = nullptr,
        .e = { ExportLocalizationAsset, 0, nullptr, 0ull },
    };

    REGISTER_TYPE(type);
}