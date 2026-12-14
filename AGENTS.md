# Agent Instructions — rsx-linux

## Summary

`rsx-linux` is the Linux x86_64 C++26 (`CMAKE_CXX_STANDARD 26`) CMake port of reSource Xtractor (RSX), an asset extractor and previewer for Respawn Source Engine games (Titanfall, Titanfall 2, Apex Legends). It replaces Win32 windowing/dialogs with SDL3 and implements RSX's D3D11 rendering interface atop an OpenGL 4.5 Core Direct State Access RHI (`src/core/render/d3d11_gl.{h,cpp}`), while preserving drop-in CLI compatibility and identical Dear ImGui visual appearance with upstream `../rsx`.

## Must-follow invariants

- Do not modify `../rsx`; use `diff -u ../rsx/src/... src/...` when verifying behavioral or UI parity against upstream.
- Preserve all CLI flags and output formats documented in `docs/CLI.md` (both `-truncatemodelmats` and `-truncatedmodelmats` are accepted for upstream doc compatibility).
- Preserve the upstream ImGui theme, font sizes (`SourceSansProRegular` 18px, `Codicons` 14px), rounded Catppuccin Mocha styling (`src/thirdparty/imgui/misc/imgui_utility.cpp`), and docking layout (`src/core/render.cpp`).
- Keep `-fno-strict-aliasing` and `-fwrapv` enabled on `rsx_core`. The IDA-decompiled RTech codecs (`src/game/rtech/utils/utils.cpp`, `src/game/rtech/cpakfile.cpp`, `src/game/rtech/patchapi.cpp`) rely on pointer type-punning and two's-complement signed integer wrap; removing either flag causes `-O3` miscompilations in `DecompressSnowflake` and RPak patching.
- Respect Linux LP64 vs Windows LLP64 type widths:
  - `long` and `unsigned long` are 8 bytes on Linux LP64. Binary format structs such as `WAVEHEADER` (`src/game/audio/wavefile.h`, 44 bytes) must use fixed-width `<cstdint>` types.
  - `wchar_t` is 4 bytes on Linux; RPak UTF-16LE strings (`src/game/rtech/assets/localization.{h,cpp}`) decode from `char16_t const *` to UTF-8.
  - Bit-scan shims in `src/core/linux_compat.h` (`_BitScanForward`, `_BitScanReverse`, `_BitScanReverse64`) intentionally take `uint32_t *` to prevent 8-byte stack overwrites on 32-bit locals, whereas `curl_easy_getinfo(..., CURLINFO_RESPONSE_CODE, &status)` requires an 8-byte `long`.
  - Under C++26 (`P3144R2`), `delete` / `delete[]` on `void *` is ill-formed; cast raw `void *` buffers back to their allocated byte/element pointer type before deletion.
- Normalize embedded Windows `\` asset path separators to `/` via `CAsset::NormalizeAssetPathSeparators` (`src/game/asset.h`) before passing asset paths to `std::filesystem::path` or suffix splitters.
- In `src/core/render/d3d11_gl.cpp`, the offscreen 3D preview FBO uses `glClipControl(GL_UPPER_LEFT, GL_ZERO_TO_ONE)` with `GL_GREATER` depth testing (cleared to `0.0f` with `glDepthMask(GL_TRUE)`) so D3D11 Reversed-Z projections and top-left UVs match upstream without flipping textures or matrices. Always restore `glClipControl(GL_LOWER_LEFT, GL_NEGATIVE_ONE_TO_ONE)` when binding the main window backbuffer for ImGui. Avoid GLSL reserved keywords (such as `packed` or `sample`) in `src/core/render/dxshader.cpp`.

## Architecture & targets

- `rsx_core` (`OBJECT` library in `CMakeLists.txt`) compiles `src/core/**` (excluding `src/core/main.cpp`), `src/game/**`, and `src/thirdparty/imgui/misc/imgui_utility.cpp` with precompiled header `src/pch.h` (`src/core/linux_compat.h`). Both `rsx` and `tests/rsx_tests` link `rsx_core`.
- Source-vendored third-party targets (`src/thirdparty/CMakeLists.txt` and `cmake/DirectXPackageProvider.cmake`):
  - `Microsoft::DirectX-Headers`, `Microsoft::DirectXMath` (with `src/thirdparty/sal_compat/sal.h`), and `Microsoft::DirectXTex` (`ENABLE_LIBPNG_SUPPORT=ON`, `BUILD_DX11=OFF`, `BUILD_DX12=OFF`).
  - `ThirdParty::imgui` (Dear ImGui `1.92.5 WIP` docking `IMGUI_VERSION_NUM 19246` + `imgui_impl_sdl3` + `imgui_impl_opengl3` + `ImPlot`), `ThirdParty::libopusenc`, `ThirdParty::miniaudio`, `ThirdParty::rad_lzb_simple`, `ThirdParty::rapidjson`, `ThirdParty::valvefilevdf`.
- Prebuilt Linux x86_64 `-fPIC` C-ABI static SDKs (`src/thirdparty/`):
  - `ThirdParty::oodle` (`liboo2corelinux64.a`, Oodle `2.9.16`)
  - `ThirdParty::radaudio` (`libradaudio_decoder_linux64.a`, `INTERFACE` `RADA_WRAP=UERA`)
  - `ThirdParty::binka` (`libbinka_ue_decode_lnx64_static.a`, `UnrealBinkAudioDecodeInterface()`)

## Build & validation

- Presets in `CMakePresets.json`:
  - `release` — GCC `-O3 -DNDEBUG` full GUI + CLI binary (`build/release/rsx`).
  - `debug` — GCC `-g -D_DEBUG` debug build (`build/debug/rsx`).
  - `nogui-release` — headless CLI-only build with `RSX_BUILD_NOGUI=ON` and zero SDL3/OpenGL linkage (`build/nogui-release/rsx`).
  - `clang-release` — Clang C++26 release build (`build/clang-release/rsx`).
  - `asan-debug` — AddressSanitizer + LeakSanitizer + UndefinedBehaviorSanitizer (`-fno-sanitize=alignment`) build (`build/asan-debug/rsx`).
- Standard check sequence before committing:
  - `cmake --preset release && cmake --build --preset release && ctest --preset release -V`
  - `cmake --preset nogui-release && cmake --build --preset nogui-release && ctest --preset nogui-release -V`
  - `cmake --preset asan-debug && cmake --build --preset asan-debug && ctest --preset asan-debug -V`
  - `cmake --preset clang-release && cmake --build --preset clang-release && ctest --preset clang-release -V`
- Keep the repository tree free of runtime outputs (`rsx_cache_db.bin`, `imgui.ini`, `exported_files/`, `latest_crash/`). Run ad-hoc CLI/GUI invocations from a temporary working directory.

## Safe E2E & visual QA

- Real game test corpus (when installed locally): `/home/master/.local/share/Steam/steamapps/common/Apex Legends/` (`paks/Win64/*.rpak`, `audio/ship/general.mbnk`).
- Never launch GUI tests on the user's active Wayland/X11 session, play audio on host devices, or write to the user's real `$HOME`. Run GUI verification inside a private `Xvfb` display and temporary `HOME`:
  ```bash
  Xvfb ":$D" -screen 0 1336x768x24 -nolisten tcp -noreset >/dev/null 2>&1 &
  env -u WAYLAND_DISPLAY DISPLAY=":$D" XDG_SESSION_TYPE=x11 \
    SDL_VIDEODRIVER=x11 SDL_AUDIODRIVER=dummy MA_NO_AUDIO=1 \
    PULSE_SERVER=/nonexistent PIPEWIRE_REMOTE=/nonexistent \
    HOME="$TMP_HOME" XDG_CONFIG_HOME="$TMP_HOME/.config" \
    XDG_CACHE_HOME="$TMP_HOME/.cache" XDG_DATA_HOME="$TMP_HOME/.local/share" \
    RSX_STEAM_PATH="/home/master/.local/share/Steam" \
    ./build/release/rsx
  ```
- For headless dialog automation, set `RSX_OPEN_DIALOG_PATHS` (`:`-separated file paths) or `RSX_SAVE_DIALOG_PATH` (`src/core/filehandling/{load,list}.cpp`) instead of interacting with system portal dialogs. Always clean up owned `rsx` and `Xvfb` PIDs via an `EXIT` trap.
