#include <pch.h>

#include <binka_ue_decode.h>
#include <oodle2.h>
#include <rada_decode.h>

#include <core/cache/cachedb.h>
#include <core/mdl/modeldata.h>
#include <core/render/dx.h>
#include <core/utils/cli_parser.h>
#include <core/utils/exportsettings.h>
#include <core/utils/gamefinder.h>
#include <core/utils/jsonutils.h>
#include <core/utils/ramen.h>
#include <game/asset.h>
#include <game/audio/wavefile.h>
#include <game/bluepoint/bp_pakfile.h>
#include <game/rtech/assets/localization.h>
#include <game/rtech/utils/utils.h>
#include <thirdparty/imgui/misc/imgui_utility.h>

#include <sys/wait.h>

// Globals normally defined in src/core/main.cpp
CDXParentHandler *g_dxHandler = nullptr;
std::atomic<uint32_t> g_maxConcurrentThreadCount = 1u;
CBufferManager g_BufferManager;

extern void PostLoadLocalizationAsset(CAssetContainer *pak, CAsset *asset);

namespace
{
struct ScopedTempDir
{
    std::filesystem::path dir;

    ScopedTempDir()
    {
        std::string tmpl = "/tmp/rsx_linux_test_XXXXXX";
        char *created = ::mkdtemp(tmpl.data());
        assert(created != nullptr);
        dir = created;
    }

    ~ScopedTempDir()
    {
        std::error_code ec;
        std::filesystem::remove_all(dir, ec);
    }

    ScopedTempDir(ScopedTempDir const &) = delete;
    ScopedTempDir &operator=(ScopedTempDir const &) = delete;
};

#define TEST_REQUIRE(cond)                                                                         \
    do                                                                                             \
    {                                                                                              \
        if (not(cond))                                                                             \
        {                                                                                          \
            std::fprintf(stderr, "TEST FAILED at %s:%d: %s\n", __FILE__, __LINE__, #cond);         \
            std::exit(1);                                                                          \
        }                                                                                          \
    } while (false)

int RunSubprocess(std::filesystem::path const &cwd, std::vector<std::string> const &args)
{
    pid_t const pid = ::fork();
    TEST_REQUIRE(pid >= 0);
    if (pid == 0)
    {
        TEST_REQUIRE(::chdir(cwd.c_str()) == 0);
        ::setenv("MA_NO_AUDIO", "1", 1);
        std::vector<char *> argv;
        argv.reserve(args.size() + 1);
        for (auto const &s : args)
            argv.push_back(const_cast<char *>(s.c_str()));
        argv.push_back(nullptr);
        ::execv(argv[0], argv.data());
        ::_exit(127);
    }

    int status = 0;
    TEST_REQUIRE(::waitpid(pid, &status, 0) == pid);
    TEST_REQUIRE(WIFEXITED(status));
    return WEXITSTATUS(status);
}

void TestOodleAndCRamen()
{
    std::string payload;
    for (int i = 0; i < 512; ++i)
    {
        payload += "Respawn_Source_Xtractor_Oodle_Kraken_Test_Block_" + std::to_string(i & 15) + "\n";
    }

    OO_SINTa const needed = OodleLZ_GetCompressedBufferSizeNeeded(OodleLZ_Compressor_Kraken, static_cast<OO_SINTa>(payload.size()));
    TEST_REQUIRE(needed > 0);

    std::vector<std::uint8_t> compressed(static_cast<std::size_t>(needed));
    OO_SINTa const compSize = OodleLZ_Compress(
        OodleLZ_Compressor_Kraken,
        payload.data(),
        static_cast<OO_SINTa>(payload.size()),
        compressed.data(),
        OodleLZ_CompressionLevel_Normal);
    TEST_REQUIRE(compSize != OODLELZ_FAILED and compSize > 0);

    // Full block decompress
    std::vector<char> decompressed(payload.size(), '\0');
    OO_SINTa const decSize = OodleLZ_Decompress(
        compressed.data(),
        compSize,
        decompressed.data(),
        static_cast<OO_SINTa>(decompressed.size()));
    TEST_REQUIRE(static_cast<std::size_t>(decSize) == payload.size());
    TEST_REQUIRE(std::memcmp(decompressed.data(), payload.data(), payload.size()) == 0);

    // Streaming OodleLZDecoder_DecodeSome path used by RPak/StarPak
    OodleLZDecoder *decoder = OodleLZDecoder_Create(
        OodleLZ_Compressor_Invalid,
        static_cast<OO_SINTa>(payload.size()),
        nullptr,
        0);
    TEST_REQUIRE(decoder != nullptr);

    std::vector<char> streamOut(payload.size(), '\0');
    std::size_t inPos = 0;
    std::size_t outPos = 0;
    while (outPos < payload.size())
    {
        OodleLZ_DecodeSome_Out out{};
        OO_BOOL const ok = OodleLZDecoder_DecodeSome(
            decoder,
            &out,
            streamOut.data(),
            static_cast<OO_SINTa>(outPos),
            static_cast<OO_SINTa>(payload.size()),
            static_cast<OO_SINTa>(payload.size() - outPos),
            compressed.data() + inPos,
            compSize - static_cast<OO_SINTa>(inPos),
            OodleLZ_FuzzSafe_No,
            OodleLZ_CheckCRC_No,
            OodleLZ_Verbosity_None,
            OodleLZ_Decode_ThreadPhaseAll);
        TEST_REQUIRE(ok);
        TEST_REQUIRE(out.decodedCount > 0 or out.compBufUsed > 0);
        outPos += static_cast<std::size_t>(out.decodedCount);
        inPos += static_cast<std::size_t>(out.compBufUsed);
    }
    OodleLZDecoder_Destroy(decoder);
    TEST_REQUIRE(std::memcmp(streamOut.data(), payload.data(), payload.size()) == 0);

    // CRamen chunk cache
    UtilsConfig->compressionLevel = eCompressionLevel::CMPR_LVL_VERYFAST;
    CRamen ramen;
    std::size_t const idx = ramen.addBack(payload.data(), payload.size());
    TEST_REQUIRE(idx == 0uz);
    std::unique_ptr<char[]> noodleOut = ramen.getIdx(idx);
    TEST_REQUIRE(noodleOut != nullptr);
    TEST_REQUIRE(std::memcmp(noodleOut.get(), payload.data(), payload.size()) == 0);
}

void TestRadAudioAndBinkAudioSymbols()
{
    // Verify RadAudio UERA wrapped symbol linkage & invalid-header safety
    std::uint8_t const dummyBytes[64] = {};
    RadAFileHeader const *radaHdr = RadAGetFileHeader(dummyBytes, sizeof(dummyBytes));
    TEST_REQUIRE(radaHdr == nullptr);

    // Verify BinkAudio UE decoder interface linkage & initialization
    UEBinkAudioDecodeInterface *binka = UnrealBinkAudioDecodeInterface();
    TEST_REQUIRE(binka != nullptr);
    TEST_REQUIRE(binka->MemoryFn != nullptr);
    TEST_REQUIRE(binka->OpenFn != nullptr);
    TEST_REQUIRE(binka->DecodeFn != nullptr);
    TEST_REQUIRE(binka->ResetStartFn != nullptr);

    std::uint32_t const memNeeded = binka->MemoryFn(48000u, 2u);
    TEST_REQUIRE(memNeeded > 0u and memNeeded < (1u << 20));
    std::vector<std::uint8_t> decoderState(memNeeded, 0u);
    TEST_REQUIRE(binka->OpenFn(decoderState.data(), 48000u, 2u, false, true) != 0u);
    binka->ResetStartFn(decoderState.data());
}

void TestDirectXTexPngDdsAndNormalRecalc(ScopedTempDir const &tmp)
{
    g_dxHandler = new CDXParentHandler(nullptr);

    constexpr std::size_t kW = 16;
    constexpr std::size_t kH = 16;
    std::vector<char> rgba(kW * kH * 4, 0);
    for (std::size_t y = 0; y < kH; ++y)
    {
        for (std::size_t x = 0; x < kW; ++x)
        {
            std::size_t const off = (y * kW + x) * 4;
            rgba[off + 0] = static_cast<char>(x * 16);
            rgba[off + 1] = static_cast<char>(y * 16);
            rgba[off + 2] = static_cast<char>(128);
            rgba[off + 3] = static_cast<char>(255);
        }
    }

    CTexture tex(rgba.data(), rgba.size(), kW, kH, DXGI_FORMAT_R8G8B8A8_UNORM, 1, 1);
    TEST_REQUIRE(tex.ConvertToFormat(DXGI_FORMAT_BC1_UNORM));

    auto const ddsPath = tmp.dir / "sample.dds";
    auto const pngPath = tmp.dir / "sample.png";
    TEST_REQUIRE(tex.ExportAsDds(ddsPath));
    TEST_REQUIRE(tex.ExportAsPng(pngPath));
    TEST_REQUIRE(std::filesystem::exists(ddsPath) and std::filesystem::file_size(ddsPath) > 128);
    TEST_REQUIRE(std::filesystem::exists(pngPath) and std::filesystem::file_size(pngPath) > 64);

    // Check DDS & PNG file magics
    {
        std::ifstream ddsIn(ddsPath, std::ios::binary);
        char magic[4]{};
        ddsIn.read(magic, 4);
        TEST_REQUIRE(std::memcmp(magic, "DDS ", 4) == 0);
    }
    {
        std::ifstream pngIn(pngPath, std::ios::binary);
        unsigned char sig[8]{};
        pngIn.read(reinterpret_cast<char *>(sig), 8);
        static constexpr unsigned char kPngSig[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
        TEST_REQUIRE(std::memcmp(sig, kPngSig, 8) == 0);
    }

    // Test BC5 normal map Z reconstruction (DirectX vs OpenGL green-invert)
    CTexture nmlDx(rgba.data(), rgba.size(), kW, kH, DXGI_FORMAT_R8G8B8A8_UNORM, 1, 1);
    TEST_REQUIRE(nmlDx.ConvertToFormat(DXGI_FORMAT_BC5_UNORM));
    CTexture nmlGl(reinterpret_cast<char const *>(nmlDx.GetPixels()), nmlDx.GetSlicePitch(), kW, kH, DXGI_FORMAT_BC5_UNORM, 1, 1);

    nmlDx.ConvertNormalOpenDX();
    nmlGl.ConvertNormalOpenGL();
    TEST_REQUIRE(nmlDx.GetPixels()[2] >= 127);
    TEST_REQUIRE(std::abs(static_cast<int>(nmlDx.GetPixels()[1]) + static_cast<int>(nmlGl.GetPixels()[1]) - 255) <= 2);

    delete g_dxHandler;
    g_dxHandler = nullptr;
}

void TestHashesMathWaveLocalizationAndCacheDB(ScopedTempDir const &tmp)
{
    // 44-byte RIFF WAVE layout on LP64
    static_assert(sizeof(WAVEHEADER) == 44);
    static_assert(sizeof(FORMATCHUNK) == 24);
    static_assert(sizeof(DATACHUNK) == 8);

    // RTech::StringToGuid slash/backslash & alignment invariance
    alignas(16) char alignedBuf[128] = "  settings/base_itemflavors.rpak";
    std::uint64_t const gSlashAligned = RTech::StringToGuid("settings/base_itemflavors.rpak");
    std::uint64_t const gBackslash = RTech::StringToGuid("settings\\base_itemflavors.rpak");
    std::uint64_t const gUnaligned = RTech::StringToGuid(alignedBuf + 2);
    TEST_REQUIRE(gSlashAligned != 0);
    TEST_REQUIRE(gSlashAligned == gBackslash);
    TEST_REQUIRE(gSlashAligned == gUnaligned);

    // Unaligned SIMD math verification (must never SIGSEGV on unaligned stack structs)
    std::uint8_t padByte = 1;
    UNUSED(padByte);
    QAngle const qang{30.0f, 45.0f, -15.0f};
    Quaternion q1{};
    AngleQuaternion(qang, q1);
    TEST_REQUIRE(q1.IsValid());

    RadianEuler const reul{0.2f, -0.4f, 0.7f};
    Quaternion q2{};
    AngleQuaternion(reul, q2);
    TEST_REQUIRE(q2.IsValid());

    Quaternion qBlend{};
    QuaternionBlend(q1, q2, 0.35f, qBlend);
    TEST_REQUIRE(qBlend.IsValid());

    matrix3x4_t m1{}, m2{}, mOut{};
    QuaternionMatrix(q1, Vector{1.0f, 2.0f, 3.0f}, m1);
    QuaternionMatrix(q2, Vector{-4.0f, 5.0f, -6.0f}, m2);
    ConcatTransforms(m1, m2, mOut);
    TEST_REQUIRE(std::isfinite(mOut[0][3]) and std::isfinite(mOut[2][3]));

    // Test via CAsset path normalization + CacheDB
    auto const cacheFile = (tmp.dir / "rsx_cache_db.bin").string();
    CCacheDBManager db;
    db.Add("models\\weapons\\r97\\ptpov_r97.rmdl");
    TEST_REQUIRE(db.SaveToFile(cacheFile));

    CCacheDBManager dbReloaded;
    TEST_REQUIRE(dbReloaded.LoadFromFile(cacheFile));
    auto const entry = dbReloaded.TryGetEntry(RTech::StringToGuid("models/weapons/r97/ptpov_r97.rmdl"));
    TEST_REQUIRE(entry.has_value());

    TEST_REQUIRE(CAsset::NormalizeAssetPathSeparators("models\\weapons\\r97\\ptpov_r97.rmdl") == "models/weapons/r97/ptpov_r97.rmdl");

    // JSON_ParseNumber with C++26 std::from_chars
    rapidjson::Document doc;
    doc.Parse(R"({"dec":"42","hex":"0x2A","flt":"3.5"})");
    int decVal = 0;
    int hexVal = 0;
    float fltVal = 0.0f;
    TEST_REQUIRE(JSON_ParseNumber(doc, "dec", decVal) and decVal == 42);
    TEST_REQUIRE(JSON_ParseNumber(doc, "hex", hexVal) and hexVal == 42);
    TEST_REQUIRE(JSON_ParseNumber(doc, "flt", fltVal) and std::abs(fltVal - 3.5f) < 1e-5f);
}

std::filesystem::path WriteSyntheticBpkFile(std::filesystem::path const &dir)
{
    std::string const content0 = "// synthetic squirrel script 0\nglobal function InitTest\n";
    std::string const content1 = "\"WeaponData\"\n{\n\t\"damage\" \"25\"\n}\n";

    std::size_t const hdrSize = sizeof(bpkhdr_v6_t);
    std::size_t const filesSize = 2 * sizeof(bpkfile_v6_t);
    std::size_t const unksSize = 2 * sizeof(int);
    std::size_t const chunksSize = 2 * sizeof(int);
    std::size_t const dataOffset = hdrSize + filesSize + unksSize + chunksSize;
    std::size_t const dataSize = content0.size() + content1.size();

    std::vector<char> buf(dataOffset + dataSize, 0);
    auto *hdr = reinterpret_cast<bpkhdr_v6_t *>(buf.data());
    hdr->id = BP_PAK_ID;
    hdr->version = SWAP32(BP_PAK_VER_R1);
    hdr->fileCount = SWAP32(2);
    hdr->unk = 0;
    hdr->chunkSize = SWAP32(65536);
    hdr->chunkCount = SWAP32(2);
    hdr->dataOffset = SWAP32(static_cast<int>(dataOffset));
    hdr->dataSize = SWAP32(static_cast<int>(dataSize));
    hdr->patchCount = 0;

    auto *files = reinterpret_cast<bpkfile_v6_t *>(buf.data() + hdrSize);
    files[0].hash[0] = 0x11223344;
    files[0].hash[1] = 0x55667788;
    files[0].unk_8 = 0;
    files[0].chunkStart = SWAP32(0);
    files[0].decompressedSize = SWAP32(static_cast<int>(content0.size()));
    files[0].dataStartOffset = SWAP32(static_cast<int>(dataOffset));
    files[0].dataEndOffset = SWAP32(static_cast<int>(dataOffset + content0.size()));

    files[1].hash[0] = static_cast<int>(0xAABBCCDDu);
    files[1].hash[1] = 0x12345678;
    files[1].unk_8 = 0;
    files[1].chunkStart = SWAP32(1);
    files[1].decompressedSize = SWAP32(static_cast<int>(content1.size()));
    files[1].dataStartOffset = SWAP32(static_cast<int>(dataOffset + content0.size()));
    files[1].dataEndOffset = SWAP32(static_cast<int>(dataOffset + dataSize));

    auto *chunkSizes = reinterpret_cast<int *>(buf.data() + hdrSize + filesSize + unksSize);
    chunkSizes[0] = SWAP32(static_cast<int>(content0.size()));
    chunkSizes[1] = SWAP32(static_cast<int>(content1.size()));

    std::memcpy(buf.data() + dataOffset, content0.data(), content0.size());
    std::memcpy(buf.data() + dataOffset + content0.size(), content1.data(), content1.size());

    auto const bpkPath = dir / "test_bundle.bpk";
    std::ofstream ofs(bpkPath, std::ios::binary);
    ofs.write(buf.data(), static_cast<std::streamsize>(buf.size()));
    ofs.close();
    return bpkPath;
}

void TestCliApiEndToEnd(ScopedTempDir const &tmp)
{
    std::string const rsxBin = RSX_TEST_BINARY_PATH;
    TEST_REQUIRE(std::filesystem::exists(rsxBin));

    // 1. Unit-check every CLI flag parsed by RSXSettings_t::SetFromCLI
    {
        char arg0[] = "rsx";
        char arg1[] = "-nogui";
        char arg2[] = "-matltextures";
        char arg3[] = "-exportfullpaths";
        char arg4[] = "-exportdependencies";
        char arg5[] = "-nocachedb";
        char arg6[] = "-exportrigsequences";
        char arg7[] = "-truncatedmodelmats";
        char arg8[] = "-useqci";
        char arg9[] = "--nmlrecalc";
        char arg10[] = "opengl";
        char arg11[] = "--texturenames";
        char arg12[] = "semantic";
        char arg13[] = "--qcmajor";
        char arg14[] = "53";
        char arg15[] = "--qcminor";
        char arg16[] = "2";
        char arg17[] = "--exportdir";
        char arg18[] = "/tmp/custom_out";
        char *argv[] = {
            arg0, arg1, arg2, arg3, arg4, arg5, arg6, arg7, arg8,
            arg9, arg10, arg11, arg12, arg13, arg14, arg15, arg16, arg17, arg18};
        CCommandLine cli(static_cast<int>(std::size(argv)), argv);
        RSXSettings_t s{};
        s.SetDefaultValues(&cli);

        TEST_REQUIRE(IS_NOGUI(&cli));
        TEST_REQUIRE(s.exportMaterialTextures);
        TEST_REQUIRE(s.exportPathsFull);
        TEST_REQUIRE(s.exportAssetDeps);
        TEST_REQUIRE(s.disableCachedNames);
        TEST_REQUIRE(s.exportRigSequences);
        TEST_REQUIRE(s.exportModelMatsTruncated);
        TEST_REQUIRE(s.exportQCIFiles);
        TEST_REQUIRE(s.exportNormalRecalcSetting == NML_RECALC_OGL);
        TEST_REQUIRE(s.exportTextureNameSetting == TXTR_NAME_SMTC);
        TEST_REQUIRE(s.qcMajorVersion == 53);
        TEST_REQUIRE(s.qcMinorVersion == 2);
        TEST_REQUIRE(s.GetExportDirectory() == std::filesystem::path("/tmp/custom_out"));
    }

    // 2. End-to-end subprocess tests against synthetic .bpk container
    auto const bpkPath = WriteSyntheticBpkFile(tmp.dir);
    auto const txtListPath = tmp.dir / "assets.txt";
    auto const csvListPath = tmp.dir / "assets.csv";
    auto const exportDir = tmp.dir / "out_export";

    // 2a. Zero-file `-nogui` invocation must exit cleanly without hanging
    TEST_REQUIRE(RunSubprocess(tmp.dir, {rsxBin, "-nogui", "-nocachedb"}) == 0);

    // 2b. `--list` TXT format
    TEST_REQUIRE(RunSubprocess(tmp.dir, {
        rsxBin, "-nogui", "-nocachedb",
        "--parsethreads", "2", "--exportthreads", "2",
        "--list", txtListPath.string(), "--listformat", "txt",
        bpkPath.string()
    }) == 0);
    TEST_REQUIRE(std::filesystem::exists(txtListPath));
    {
        std::ifstream ifs(txtListPath);
        std::string content((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
        TEST_REQUIRE(content.find("bpkfile/0x5566778811223344") != std::string::npos);
        TEST_REQUIRE(content.find("bpkfile/0x12345678AABBCCDD") != std::string::npos);
    }

    // 2c. `--list` CSV format
    TEST_REQUIRE(RunSubprocess(tmp.dir, {
        rsxBin, "-nogui",
        "--list", csvListPath.string(), "--listformat", "csv",
        bpkPath.string()
    }) == 0);
    TEST_REQUIRE(std::filesystem::exists(csvListPath));
    {
        std::ifstream ifs(csvListPath);
        std::string headerLine;
        std::getline(ifs, headerLine);
        TEST_REQUIRE(headerLine == "type,guid,file_name,asset_name");
        std::string row1;
        std::getline(ifs, row1);
        TEST_REQUIRE(row1.starts_with("bpwf,") and row1.find(",test_bundle.bpk,bpkfile/0x") != std::string::npos);
    }

    // 2d. `-export` with `--exportdir`, `--exporttypes bpwf`, and `--exportfilter`
    TEST_REQUIRE(RunSubprocess(tmp.dir, {
        rsxBin, "-nogui", "-export", "-exportfullpaths",
        "--exportdir", exportDir.string(),
        "--exporttypes", "bpwf",
        "--exportfilter", "5566778811223344",
        bpkPath.string()
    }) == 0);
    auto const exportedBin0 = exportDir / "bpkfile" / "0x5566778811223344.bin";
    auto const exportedBin1 = exportDir / "bpkfile" / "0x12345678AABBCCDD.bin";
    TEST_REQUIRE(std::filesystem::exists(exportedBin0));
    TEST_REQUIRE(not std::filesystem::exists(exportedBin1));
    {
        std::ifstream ifs(exportedBin0);
        std::string body((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
        TEST_REQUIRE(body == "// synthetic squirrel script 0\nglobal function InitTest\n");
    }
}
void TestModelParsedDataPartialLifecycle()
{
    // Regression test: ModelParsedData_t constructed from a studiohdr with non-zero
    // section offsets, move-assigned, and destroyed without running PostLoad
    // (as in `rsx -nogui --list` / `--depfilepath` or AnimRigAsset cleanup) must
    // keep unallocated section pointers null rather than freeing raw file offsets.
    r5::studiohdr_v16_t hdr{};
    hdr.boneHdrOffset = 64;
    hdr.boneDataOffset = 96;
    hdr.boneCount = 0;
    hdr.textureindex = 128;
    hdr.numtextures = 0;
    hdr.skinindex = 160;
    hdr.numskinfamilies = 0;
    hdr.groupHeaderOffset = 192;
    hdr.groupHeaderCount = 1;
    hdr.lodOffset = 224;
    hdr.lodCount = 1;
    hdr.bodypartindex = 256;
    hdr.numbodyparts = 1;
    hdr.localseqindex = 288;
    hdr.numlocalseq = 0;

    ModelParsedData_t dst;
    dst = ModelParsedData_t(&hdr, AssetVersion_t{16, 0}, 0, 512);
    TEST_REQUIRE(dst.bones == nullptr);
    TEST_REQUIRE(dst.materials == nullptr);
    TEST_REQUIRE(dst.skins == nullptr);
    TEST_REQUIRE(dst.hwGroups == nullptr);
    TEST_REQUIRE(dst.lods == nullptr);
    TEST_REQUIRE(dst.bodyparts == nullptr);
    TEST_REQUIRE(dst.localSequences == nullptr);
    TEST_REQUIRE(dst.storedOffsets.bones[0] == static_cast<std::uint32_t>(FIX_OFFSET(hdr.boneHdrOffset)));
    TEST_REQUIRE(dst.storedOffsets.bones[1] == static_cast<std::uint32_t>(FIX_OFFSET(hdr.boneDataOffset)));
    TEST_REQUIRE(dst.storedOffsets.bodyparts[0] == static_cast<std::uint32_t>(FIX_OFFSET(hdr.bodypartindex)));
}

} // namespace

int main()
{
    ScopedTempDir tmp;
    TestOodleAndCRamen();
    TestRadAudioAndBinkAudioSymbols();
    TestDirectXTexPngDdsAndNormalRecalc(tmp);
    TestHashesMathWaveLocalizationAndCacheDB(tmp);
    TestModelParsedDataPartialLifecycle();
    TestCliApiEndToEnd(tmp);
    std::puts("ALL RSX-LINUX UNIT & CLI TESTS PASSED.");
    return 0;
}
