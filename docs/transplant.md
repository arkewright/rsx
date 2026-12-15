# Linux C++26 Transplantation Notes

This document describes how upstream Windows RSX (`MSVC` / `.vcxproj` / `Win32` / `Direct3D 11`) was transplanted to Linux x86_64 (`CMake` + `C++26`), including every third-party library used, its exact origin, and the subsystem adaptations required to preserve CLI and GUI parity.

---

## 1. Third-Party Libraries and Origins

All third-party dependencies are normalized into explicit CMake targets in `src/thirdparty/CMakeLists.txt` and `CMakeLists.txt`. They come from four sources:

### 1.1 Proprietary Linux Static SDKs Copied from Local Unreal Engine

Upstream Windows RSX linked Windows-only prebuilt binaries (`oo2core_9_win64.dll`/`.lib`, `radaudio_decoder_win64_msvc.lib`, `binka_ue_decode_win64_static.lib`). These were replaced with Clang-built Linux x86_64 `-fPIC` C-ABI static archives copied from `/home/master/dev/UnrealEngine`:

| Library | Version | CMake Target | Local Path in `rsx-linux` | Exact Source in `/home/master/dev/UnrealEngine` | Purpose |
| ------- | ------- | ------------ | ------------------------- | ----------------------------------------------- | ------- |
| **Oodle Data Compression** | `2.9.16` | `ThirdParty::oodle` | `src/thirdparty/oodle/{oodle2.h, oodle2base.h, liboo2corelinux64.a}` | `Engine/Source/Runtime/OodleDataCompression/Sdks/2.9.16/{include,lib/Linux/liboo2corelinux64.a}` | Oodle LZ decompression for RPak/StarPak streamed buffers (`RTech::DecompressStreamedBuffer`) |
| **RAD Audio Codec** | UE5 SDK | `ThirdParty::radaudio` | `src/thirdparty/radaudio/{rada_decode.h, rada_encode.h, rada_file_header.h, libradaudio_decoder_linux64.a}` | `Engine/Source/Runtime/RadAudioCodec/SDK/{Include,Lib/libradaudio_decoder_linux64.a}` | Miles `.mbnk` / `.mstr` RadAudio stream decoding (`RADA_WRAP=UERA`) |
| **Bink Audio Decoder** | UE5 SDK | `ThirdParty::binka` | `src/thirdparty/binka/{binka_ue_decode.h, binka_ue_file_header.h, libbinka_ue_decode_lnx64_static.a}` | `Engine/Source/Runtime/BinkAudioDecoder/SDK/BinkAudio/{Include,Lib/libbinka_ue_decode_lnx64_static.a}` | Miles `.mbnk` / `.mstr` BinkA stream decoding via `UnrealBinkAudioDecodeInterface()` |

### 1.2 Open-Source Libraries Fetched from Upstream GitHub Repositories

Windows SDK DirectX headers/libraries and the Win32/DX11 Dear ImGui backends were replaced with upstream MIT-licensed sources:

| Library | Version / Commit | CMake Target | Local Path in `rsx-linux` | Upstream Origin | Purpose |
| ------- | ---------------- | ------------ | ------------------------- | --------------- | ------- |
| **Microsoft DirectX-Headers** | `bd514ce9b0c3` | `Microsoft::DirectX-Headers` | `src/thirdparty/directx-headers/` | `https://github.com/microsoft/DirectX-Headers` (`bd514ce9b0c3504610e27a5d51a2f9c31063c281`) | Cross-platform `directx/dxgiformat.h` and `wsl/winadapter.h` Linux Win32/COM type adapters |
| **Microsoft DirectXMath** | `d9639569f69b` | `Microsoft::DirectXMath` | `src/thirdparty/directxmath/` + `src/thirdparty/sal_compat/sal.h` | `https://github.com/microsoft/DirectXMath` (`d9639569f69b0c3557ccfeeccca0c84f251555ab`) | SSE SIMD vector/matrix math replacing Windows SDK `<DirectXMath.h>`, paired with a minimal SAL shim avoiding GNU `libstdc++` `__in`/`__out` macro collisions |
| **Microsoft DirectXTex** | `d6d4553ea49a` | `Microsoft::DirectXTex` | `src/thirdparty/directxtex/` | `https://github.com/microsoft/DirectXTex` (`d6d4553ea49a51756b47125c6bc22c7e34d7f805`) | CPU BC1–BC7 block decompression, mip/format conversion, DDS I/O, and `libpng`-backed PNG export (`DirectXTexPNG.h`, `BUILD_DX11=OFF`, `BUILD_DX12=OFF`, `BC_USE_OPENMP=ON`, `ENABLE_LIBPNG_SUPPORT=ON`) replacing Windows WIC |
| **Dear ImGui SDL3 + OpenGL3 Backends** | `1.92.5 WIP` (`19246`) @ `26ff93dadc85` | `ThirdParty::imgui` | `src/thirdparty/imgui/backends/imgui_impl_{sdl3,opengl3}*` | `https://github.com/ocornut/imgui` (`docking` branch, commit `26ff93dadc85c54fc6a467239fe91726540fef2a`) | Exact version-matched SDL3 platform backend and OpenGL 3/4 renderer backend replacing `imgui_impl_win32` and `imgui_impl_dx11` |

### 1.3 Libraries Retained from Upstream `rsx/src/thirdparty/`

Cross-platform C/C++ libraries already vendored in upstream `rsx` were preserved in-tree to guarantee identical runtime behavior and UI styling:

| Library | Version | CMake Target | Local Path in `rsx-linux` | Origin | Purpose |
| ------- | ------- | ------------ | ------------------------- | ------ | ------- |
| **Dear ImGui + ImPlot + ImOGuizmo + RSX UI Extensions** | ImGui `1.92.5 WIP` (`19246`), ImPlot `1.1 WIP` (`10100`) | `ThirdParty::imgui` | `src/thirdparty/imgui/` | Retained from `../rsx/src/thirdparty/imgui` (upstream `ocornut/imgui`, `epezent/implot`, `c6burns/ImOGuizmo`, plus RSX `misc/imgui_utility.{h,cpp}`) | Docking UI, Catppuccin Mocha palette, embedded `SourceSansProRegular` (18px) + `Codicons` (14px) fonts, and 3D axis orientation gizmo |
| **miniaudio** | `0.11.25` | `ThirdParty::miniaudio` | `src/thirdparty/miniaudio/` | Retained from `../rsx/src/thirdparty/miniaudio` (`https://github.com/mackron/miniaudio`) | In-app audio playback using Linux ALSA/PulseAudio/PipeWire/null backends instead of Win32 WASAPI |
| **libopusenc** | `OPE_API_VERSION 0` | `ThirdParty::libopusenc` | `src/thirdparty/libopusenc/` | Retained from `../rsx/src/thirdparty/libopusenc` (`https://gitlab.xiph.org/xiph/libopusenc`) | Ogg Opus audio export (`HAVE_SYS_RANDOM_H`, `HAVE_GETRANDOM`, `HAVE_CLOCK_GETTIME`) |
| **rad_lzb_simple** | Upstream C source | `ThirdParty::rad_lzb_simple` | `src/thirdparty/rad_lzb_simple/` | Retained from `../rsx/src/thirdparty/rad_lzb_simple` | Miles Sound System LZB decompression |
| **RapidJSON** | `1.1.0` | `ThirdParty::rapidjson` | `src/thirdparty/rapidjson/` | Retained from `../rsx/src/thirdparty/rapidjson` (`https://github.com/Tencent/rapidjson`) | JSON parsing/serialization (`rson`, settings, GitHub release metadata) |
| **ValveFileVDF** | `2016` (MIT) | `ThirdParty::valvefilevdf` | `src/thirdparty/valvefilevdf/vdf_parser.hpp` | Retained from `../rsx/src/thirdparty/valvefilevdf` (`https://github.com/TinyTinni/ValveFileVDF`) | Parsing Steam `libraryfolders.vdf` and `appmanifest_*.acf` in `GameFinder` |

### 1.4 Linux System Libraries Resolved via CMake / `pkg-config`

| System Package | CMake Target | Required When | Replaces (Windows) | Purpose |
| -------------- | ------------ | ------------- | ------------------ | ------- |
| **SDL3** | `SDL3::SDL3` | `RSX_BUILD_NOGUI=OFF` | Win32 `HWND` / `WndProc` / `Comdlg32` / `Shobjidl` | X11/Wayland windowing, OpenGL 4.5 context creation, input handling, ICO icon loading, and native file/folder dialogs (`zenity` fallback) |
| **OpenGL** | `OpenGL::GL` | `RSX_BUILD_NOGUI=OFF` | `d3d11.lib` / `dxgi.lib` / `d3dcompiler.lib` | OpenGL 4.5 Core Direct State Access backend (`d3d11_gl.{h,cpp}`) and GLSL 450 preview shaders |
| **libpng + zlib** | `PNG::PNG` | Always | Windows Imaging Component (WIC) | PNG texture encoding/decoding inside `Microsoft::DirectXTex` |
| **libopus** | `PkgConfig::OPUS` | Always | Vendored Windows `opus.lib` | Opus codec backend linked by `ThirdParty::libopusenc` |
| **libcurl** | `CURL::libcurl` | `RSX_ENABLE_CURL=ON` | Vendored `libcurl_a.lib` + `Ws2_32` / `Crypt32` / `Wldap32` | HTTPS GitHub release update check |
| **pthread + libdl + libm** | `Threads::Threads`, `${CMAKE_DL_LIBS}`, `m` | Always | Win32 threads / CRT | Multithreaded RPak parsing/export, `miniaudio` dynamic backends, POSIX `flock`, BSD sockets |

---

## 2. Build System and C++26 Adaptation

- **CMake Architecture**: Replaced `rsx.sln` / `rsx.vcxproj` with `CMakeLists.txt`, `src/thirdparty/CMakeLists.txt`, `cmake/DirectXPackageProvider.cmake` (a `cmake_language(SET_DEPENDENCY_PROVIDER ...)` hook satisfying `DirectXTex`'s `find_package(directxmath)` and `find_package(directx-headers)` calls from in-tree targets), and `CMakePresets.json` (`release`, `debug`, `nogui-release`, `clang-release`, `asan-debug`).
- **Single-Compilation Core Target**: `rsx_core` (`OBJECT` library with precompiled header `src/pch.h`) compiles all engine/UI sources once with `CMAKE_CXX_STANDARD 26` and links into both `rsx` and `tests/rsx_tests`.
- **Mandatory Dialect Flags for Decompiled RTech Codecs**: Enabled `-msse4.2 -fno-strict-aliasing -fwrapv` on `rsx_core`. Upstream's IDA Hex-Rays decompiled RTech decompressors (`src/game/rtech/utils/utils.cpp`, `cpakfile.cpp`, `patchapi.cpp`) rely on MSVC's pointer type-punning and two's-complement signed integer wrap semantics.
- **C++26 Conformance Fixes**:
  - Under C++26 (`P3144R2`), `delete` / `delete[]` on `void*` is ill-formed; raw `void*` buffers in `src/core/mdl/{animdata.h,cast.cpp,modeldata.cpp}`, `src/game/model/sourcemodel.h`, and `src/game/audio/miles_bcf.cpp` are cast back to their allocated element pointer types before deletion.
  - Moved `qc::QCFile`'s inline member definitions below `struct qc::Command_t` in `src/core/mdl/qc.h` so `std::vector<Command_t>` is not instantiated on an incomplete type under Clang 23 `-std=c++26`.
  - Replaced MSVC-specific `std::from_chars` / `sprintf_s` /Annex-K assumptions with portable C++26 `std::from_chars` (`src/core/utils/jsonutils.h`) and bounds-checked shims in `src/core/linux_compat.h`.

---

## 3. Platform, LP64, and Filesystem Porting

- **LP64 vs LLP64 Type Widths**:
  - `WAVEHEADER` (`src/game/audio/wavefile.h`): replaced `unsigned long` (8 bytes on Linux LP64 vs 4 bytes on Win64) with `uint32_t`, restoring the 44-byte RIFF WAV header (`static_assert(sizeof(WAVEHEADER) == 44)`).
  - UTF-16LE Localization (`src/game/rtech/assets/localization.{h,cpp}`): replaced 4-byte Linux `wchar_t` decoding with explicit `char16_t` UTF-16LE (including surrogate pairs) to UTF-8 conversion.
  - Bit-scan intrinsics (`src/core/linux_compat.h`): typed `_BitScanForward`, `_BitScanReverse`, and `_BitScanReverse64` output parameters as `uint32_t*` (via `std::countr_zero` / `std::countl_zero`) so 32-bit locals in RTech decompressors are not corrupted by 8-byte writes.
  - `CURLRetrieveInfo` (`src/core/utils/curlutils.cpp`): changed `CURLINFO_RESPONSE_CODE` output storage from a 4-byte `enum` to `long` as required by `libcurl` on LP64.
- **POSIX Path Normalization**: Added `CAsset::NormalizeAssetPathSeparators` (`src/game/asset.h`) and normalized embedded Windows `\` separators in RPak/StarPak paths (`cpakfile.cpp`, `ui_image_atlas.cpp`, `itemflav_window.cpp`) so exported directory trees and suffix lookups behave identically on Linux filesystems.
- **OS Services**:
  - **Steam Auto-Discovery** (`src/core/utils/gamefinder.h`): implemented Linux Steam root discovery (`~/.local/share/Steam`, `~/.steam/steam`, `~/.steam/root`, Flatpak Steam, plus `RSX_STEAM_PATH` override) and case-insensitive `steamapps/common` resolution for Titanfall 2 and Apex Legends.
  - **CacheDB File Locking** (`src/core/cache/cachedb.cpp`): replaced Win32 `LockFileEx` with POSIX `flock`.
  - **UDP Bridge & Crash Handler**: ported `src/core/bridge/bridge.{h,cpp}` from Winsock2 to POSIX BSD sockets and `src/core/crashhandler.{h,cpp}` from Win32 SEH/DbgHelp to `sigaction` + `backtrace_symbols_fd` + `/proc/self/maps`.
  - **SIMD Math**: replaced MSVC-only `__m128::m128_f32` / `m128_i32` union member accesses in `src/core/math/` with portable SSE helpers (`SimdGetF32`, `SimdSetF32`, `SimdGetI32`, `SimdSetI32`).

---

## 4. SDL3 Windowing and OpenGL 4.5 Renderer (`d3d11_gl`)

- **SDL3 Windowing, Input, and Dialogs**:
  - `src/core/window.{h,cpp}` creates a `1336x768` resizable high-DPI SDL3 OpenGL 4.5 Core window and decodes the embedded PNG frame from `src/resource/icon.ico` for `SDL_SetWindowIcon`.
  - `src/core/input/input.{h,cpp}` maps SDL3 mouse/keyboard events into RSX's orbit/first-person camera controller.
  - `src/core/filehandling/{load,list}.cpp` dispatches `SDL_ShowOpenFileDialog` / `SDL_ShowSaveFileDialog` onto the main thread via `SDL_RunOnMainThread`, with a `zenity` CLI fallback and headless test hooks (`RSX_OPEN_DIALOG_PATHS`, `RSX_SAVE_DIALOG_PATH`).
- **OpenGL 4.5 Direct State Access RHI (`src/core/render/d3d11_gl.{h,cpp}`)**:
  - Implements RSX's `ID3D11Device`, `ID3D11DeviceContext`, `IDXGISwapChain`, buffer, texture, SRV/RTV/DSV, sampler, rasterizer, depth-stencil, and input-layout interfaces over OpenGL 4.5 Core DSA (`glCreateBuffers`, `glCreateTextures`, `glCreateFramebuffers`, `glCreateVertexArrays`).
  - Applies `glClipControl(GL_UPPER_LEFT, GL_ZERO_TO_ONE)` when rendering into the offscreen 3D/2D scene preview FBO and restores `glClipControl(GL_LOWER_LEFT, GL_NEGATIVE_ONE_TO_ONE)` for the main ImGui backbuffer, preserving upstream's D3D11 Reversed-Z (`D3D11_COMPARISON_GREATER`, depth clear `0.0f`) and top-left UV coordinates without inverting matrices or textures.
  - Ported all 8 built-in preview shaders (`prim_vs`, `prim_ps`, `model_vs`, `model_ps`, `bsp_ps`, `vertexLitBump_vs`, `vertexLitFlat_vs`, `vertexUnlitTS_vs`) from HLSL to `#version 450 core` GLSL in `src/core/render/dxshader.cpp`.

---

## 5. Bugs Fixed During Linux & Sanitizer Verification

Testing under `GCC 16 -O3`, `Clang 23`, `ASan + LSan + UBSan`, and live Apex Legends RPak/StarPak/MBnk assets surfaced and resolved several latent upstream defects:

- **`RTech::DecompressSnowflake` / `DecompressPakFile` / `patchapi` UB**: fixed 32-bit shift undefined behavior (`1ULL << unk1` for bit widths `>= 32`), uninitialized upper 32-bit partial register writes (`LODWORD`/`LOBYTE` on 64-bit locals), negative pointer-wrap indexing in `DecompressPakFile`, 16-byte tail padding on `DecompressSnowflake` output buffers for 4-byte match copies, and a one-past-end loop increment read in `patchapi.cpp`.
- **Headless `-nogui` Hang & Filtered Export Leak**: ensured `m_doneLoad` / `m_donePostLoad` (`std::atomic<bool>`) always complete for non-RPak containers and override-only asset sets, prevented `--exportfilter` / `--exporttypes` from overwriting `g_assetData.v_assets` in place, and called `ClearLoadState()` on shutdown.
- **Memory & Lifetime Fixes**: added `std::default_delete<char[]>()` to `std::shared_ptr<char>` array allocations in `CCacheDBManager`, zero-initialized `CDXParentHandler` and `CAsset` members, fixed `TextFilter::Build` dangling slice pointers, fixed `RMAXAnim` move assignment, and locked `CParallelTask::clear()`.
