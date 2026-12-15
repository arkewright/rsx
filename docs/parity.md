# CLI and GUI Parity with Upstream `rsx`

This document records the CLI API and Dear ImGui GUI parity audit comparing `rsx-linux` (`CMake` / `C++26` / `SDL3` / `OpenGL 4.5`) against the upstream Windows reference checkout in `../rsx` (`MSVC` / `Win32` / `Direct3D 11`).

**Verdict**: `rsx-linux` preserves drop-in CLI compatibility (every documented and undocumented flag, option, output format, and export directory layout) and 1:1 Dear ImGui GUI parity (layout, Catppuccin Mocha styling, typography, shortcuts, dialogs, game discovery, 2D/3D/audio previews, and UDP bridge), with targeted POSIX/Linux adaptations and upstream memory-safety fixes itemized below.

---

## 1. CLI API Parity

CLI parsing and dispatch live in `src/core/utils/cli_parser.{h,cpp}`, `src/core/utils/exportsettings.{h,cpp}`, `src/core/filehandling/{load,list}.cpp`, and `src/core/main.cpp`.

### 1.1 Single-Dash Boolean Flags

| Flag | Documented in `docs/CLI.md` | Upstream `rsx` | `rsx-linux` | Parity Notes |
| ---- | --------------------------- | -------------- | ----------- | ------------ |
| `-nogui` | Yes | Supported (`IS_NOGUI`) | Supported (`IS_NOGUI`) | Identical; also forced `true` at compile time when `RSX_BUILD_NOGUI=ON` (`nogui-release` preset) |
| `-export` | Yes | Supported | Supported | Identical; triggers `ProcessAssetsPostLoad()` and batch asset export |
| `-matltextures` | Yes | Supported | Supported | Identical (`exportMaterialTextures`) |
| `-exportfullpaths` | Yes | Supported | Supported | Identical (`exportPathsFull`) |
| `-exportdependencies` | Yes | Supported | Supported | Identical (`exportAssetDeps`) |
| `-exportrigsequences` | Yes | Supported | Supported | Identical (`exportRigSequences`) |
| `-nocachedb` | Yes | Supported | Supported | Identical (`disableCachedNames`) |
| `-truncatemodelmats` | Code name in `../rsx` | Supported | Supported | Upstream `exportsettings.cpp` checks `-truncatemodelmats` |
| `-truncatedmodelmats` | Spelling in `docs/CLI.md` | Ignored in `../rsx` | Supported | Added as an alias so both the upstream source spelling and `docs/CLI.md` spelling work |
| `-useqci` | Yes | Supported | Supported | Identical (`exportQCIFiles`) |
| `-validate` | Undocumented | Supported | Supported | Identical (`ValidateLoadedPakFiles()`) |
| `-validateload` | Undocumented | Supported | Supported | Identical (`m_validateAssetLoading`) |

### 1.2 Double-Dash Options and Positional Arguments

| Option / Input | Values | Documented in `docs/CLI.md` | Parity Status |
| -------------- | ------ | --------------------------- | ------------- |
| `--nmlrecalc` | `none`, `directx`, `opengl` (case-insensitive) | Yes | Identical (`NML_RECALC_{NONE,DX,OGL}`) |
| `--texturenames` | `guid`, `stored`, `text`, `semantic` (case-insensitive) | Yes | Identical (`TXTR_NAME_{GUID,REAL,TEXT,SMTC}`) |
| `--qcmajor` | `uint16_t` (default `49`) | Yes | Identical |
| `--qcminor` | `uint16_t` (default `0`) | Yes | Identical |
| `--exportdir` | Directory path (default `<cwd>/exported_files`) | Yes | Identical |
| `--exporttypes` | Comma-separated 1–4 char FourCCs (e.g. `txtr,matl,mdl_`) | Yes | Identical (`CLI_GetCommaSeparatedAssetTypes`) |
| `--exportthreads` | Integer clamped to `[1, maxThreads]` (`-nogui`) | Yes | Identical |
| `--parsethreads` | Integer clamped to `[1, maxThreads]` (`-nogui`) | Yes | Identical |
| `--list` | Output file path | Yes | Identical |
| `--listformat` | `txt` (default), `csv` (case-insensitive) | Yes | Identical |
| `--exportfilter` | `TextFilter` (`incl,-excl`) or numeric GUID | Undocumented | Identical (`FilterAssetsByNames_CommandLine`) |
| `--loadwhitelist` | Comma-separated FourCCs (`-nogui`) | Undocumented | Identical (`CLI_HandleAssetTypeWhitelist`) |
| `--depfilepath` | Output file path | Undocumented | Identical |
| `--depfileformat` | `adjlist` (default, case-insensitive) | Undocumented | Identical (`ExportDependenciesToFileStream_AdjList`) |
| Positional paths | `.rpak`, `.mbnk`, `.mdl`, `.bpk`, `.vpk`, or directories | Yes | Identical (`GetFirstNonFlagArgIdx()` + `GroupPathByExtension`) |

### 1.3 Output Formats, CacheDB, and Export Layouts

- **Asset list `txt`**: newline-separated asset names matching the GUI `Asset List`.
- **Asset list `csv`**: `type,guid,file_name,asset_name` header with 4-character asset type, lowercase hex GUID, container filename, and asset name.
- **Dependency graph `adjlist`**: `<asset_name>,<resolved_dep_name_or_16HEX*>,...` rows for RPak assets.
- **Export directory trees**: default `<exportdir>/<asset_type_folder>/...` layout and `-exportfullpaths` `<exportdir>/<full_asset_path>` layout match upstream across models (`cast`, `rmax`, `smd`/`qc`/`qci`, `rmdl`, `stl`, `obj`), textures (`png`, `dds`), materials, UI images/atlases/fonts, audio (`wav`, `opus`), scripts, datatables, settings, subtitles, and localization.
- **Cache database (`rsx_cache_db.bin`)**: identical binary v2 header, CRC32 validation, v1 auto-upgrade, and `RTech::StringToGuid` hashing (`/` and `\` produce identical 64-bit GUIDs), using POSIX `flock` in place of Win32 `LockFileEx`.

### 1.4 Intentional Linux CLI Differences and Upstream Fixes

1. **POSIX path separators**: Upstream Windows formats asset names via `std::filesystem::path::make_preferred()` (`\`). `rsx-linux` normalizes embedded `\` separators to `/` (`CAsset::NormalizeAssetPathSeparators` in `src/game/asset.h`) so `txt`/`csv`/`adjlist` outputs and exported directory trees create clean POSIX subdirectories rather than literal backslashes in filenames.
2. **Caller working directory preservation**: In Release GUI mode (`!IS_NOGUI`), upstream Windows calls `RestoreCurrentWorkingDirectory()` (`chdir` to the directory containing `rsx.exe`) to work around Windows Explorer drag-onto-executable behavior. `rsx-linux` preserves the invoking shell's working directory in both GUI and `-nogui` modes.
3. **Non-RPak and zero-file `-nogui` completion**: Fixed an upstream spin-wait hang in `OnCLILoadComplete` when loading non-RPak containers (`.bpk`, `.mbnk`, `.mdl`, `.vpk`) or empty file sets by making `m_doneLoad` and `m_donePostLoad` `std::atomic<bool>` and always signaling completion (`src/core/filehandling/load.cpp`, `src/game/asset.cpp`).
4. **Filtered export + `--list` isolation**: Fixed `OnCLILoadComplete` mutating `g_assetData.v_assets` in place during `--exporttypes` / `--exportfilter` runs so combined `-export` + `--list` / `--depfilepath` invocations still list all loaded assets and free every `CAsset*` on shutdown.
5. **Pre-`PostLoad` `ModelParsedData_t` teardown safety**: Separated temporary 32-bit `studiohdr` section offsets into `ModelStoredOffsets` (`src/core/mdl/modeldata.h`) instead of stuffing raw offsets into heap array pointers before `ProcessAssetsPostLoad()`, and marked `ModelModelData_t::GenerateName` allocations with `nameInMem = true`, eliminating `free(): invalid pointer` crashes on `-nogui` runs without `-export` (`--list`, `--depfilepath`, `-validate`) and LSan leaks on `-export`.

---

## 2. GUI Parity

`src/core/render.cpp` (the main Dear ImGui application UI), `src/core/render/uistate.h`, `src/core/render/ui/{styles.h,log_window.cpp,itemflav_window.cpp}`, and all per-asset preview callbacks in `src/game/**` are retained directly from upstream `../rsx`.

### 2.1 Visual Theme, Typography, and Windowing

| Surface | Upstream `rsx` | `rsx-linux` | Parity Status |
| ------- | -------------- | ----------- | ------------- |
| **Window & Icon** | Win32 `1336x768` resizable `"reSource Xtractor"` (`IDI_ICON1`) | SDL3 `1336x768` resizable OpenGL 4.5 Core `"reSource Xtractor"` (`icon.ico` PNG frame) | Identical dimensions, title, centering, and icon |
| **Toolkit Versions** | Dear ImGui `1.92.5 WIP` (`19246`, docking + viewports) + ImPlot `1.1 WIP` | Same vendored Dear ImGui `19246` + ImPlot `1.1 WIP` (`imgui_impl_sdl3` + `imgui_impl_opengl3`) | Identical |
| **Theme & Metrics** | Catppuccin Mocha palette, rounded borders/tabs/frames (`imgui_utility.cpp`) | Unmodified `ImGuiHandler::SetStyle()` | Identical |
| **Primary & Icon Fonts** | Embedded `SourceSansProRegular` (18px) + `Codicons` (14px) | Same embedded `SourceSansProRegular` (18px) + `Codicons` (14px) | Identical |
| **CJK / Cyrillic Fallbacks** | `%SYSTEMROOT%\Fonts\{simsun.ttc, malgun.ttf, micross.ttf}` | System font lookup (`NotoSansCJK-Regular.ttc` / `wqy-microhei.ttc`, `NotoSans-Regular.ttf` / `DejaVuSans.ttf` / `LiberationSans-Regular.ttf`) | Platform-equivalent optional glyph merge |
| **Splash Screen** | Win32 popup (`#ifdef SPLASHSCREEN`, disabled by default) | SDL3 borderless popup (`#ifdef SPLASHSCREEN`, disabled by default) | Identical default and geometry (`706x427`) |

### 2.2 DockSpace, Menus, Shortcuts, and Windows

- **Top Menu Bar & Global Shortcuts**:
  - `File > Open` (`Ctrl+O`) and `File > Unload Files` (`Ctrl+W`), disabled with tooltip while `inJobAction` is active.
  - `Edit > Settings` and `Edit > Logs`.
  - Yellow warning (`ICON_CI_WARNING`) and red error (`ICON_CI_ERROR`) counters plus right-aligned `Avg %.3f ms/frame (%.1f FPS)` readout.
- **4-Panel `MainDockSpace`**:
  - Left (`0.25f`): `Asset List` and `File Info` tab stack.
  - Center (passthru, `ImGuiWindowFlags_NoMove`): `Scene`.
  - Right (`0.25f`): `Asset Info`.
- **Welcome Box (`reSource Xtractor`)**:
  - Shown whenever no containers are loaded and no load job is running (`600px` centered non-resizable card).
  - `Open File...` button, `Compatible Game Installations` table (`Open common.rpak` for Titanfall 2, `Open Skin Finder` for Apex Legends), and GitHub release update link (`libcurl`).
- **`Asset List` Panel**:
  - `Export` menu (`Export selected asset(s)`, `Export all for selected type`, `Export all for selected pak`, `Export all for selected pak and type`, `Export all`, `Export list of asset names...`) and total/filtered asset counter.
  - `Filter (incl,-excl)` search bar supporting comma-separated include/exclude tokens and direct numeric/hex GUID matching.
  - 4-column sortable, reorderable, hideable multi-select table (`Type`, `Name`, `GUID` [hidden by default], `File`), color-coded asset FourCC/version badges, cyan exported-state highlight, red unloaded-type highlight, double-click export, and right-click context menu (`Copy asset names`, `Copy asset guids`, `Export selected assets`).
- **`File Info`, `Asset Info`, `Settings`, `Logs`, `Skin Finder`, Overlays**:
  - `File Info`: container selector combo and per-container metadata UI.
  - `Asset Info`: `File > Export > Quick Export`, read-only `Name`/`GUID` fields, expandable 5-column `Asset Dependencies` table with per-dependency `Export` buttons, and asset-specific inspector tabs/controls.
  - `Settings`: `General` (`Check for updates`, `RSX Bridge Port`), `Export`, `Export (Textures)`, `Export (Models)`, `Parsing`, `Preview`, and per-asset `Load Asset Type` + `Format` controls.
  - `Logs`: timestamped filterable log table (`log_window.cpp`).
  - `Skin Finder`: character/weapon/skin browser (`itemflav_window.cpp`) with 25x25 icon thumbnails and localization integration.
  - Centered loading/exporting progress modal (`HandleProgressBar()`) and `ImGuiNotify` toast notifications.

### 2.3 2D/3D Rendering, Camera Controls, Audio, and Bridge

- **OpenGL 4.5 DSA RHI (`src/core/render/d3d11_gl.{h,cpp}`)**: implements RSX's D3D11 device/context/resource interfaces and all 8 preview shaders (`prim_vs`, `prim_ps`, `model_vs`, `model_ps`, `bsp_ps`, `vertexLitBump_vs`, `vertexLitFlat_vs`, `vertexUnlitTS_vs`) in `#version 450 core` GLSL. Offscreen scene rendering uses `glClipControl(GL_UPPER_LEFT, GL_ZERO_TO_ONE)` with `GL_GREATER` depth testing cleared to `0.0f`, matching upstream D3D11 Reversed-Z and top-left UVs without flipping textures or projection matrices.
- **3D Model Preview (`mdlpreview.cpp`)**: textured/lit/wireframe/hitbox rendering, floor grid (`grid.cpp`), top-right `ImOGuizmo` `X`/`Y`/`Z` orientation gizmo, bottom-left vertical zoom slider (`+/-`), skin/bodypart/LOD/sequence selectors, and SDL3 relative-mouse orbit/first-person camera controls (`WASD`, `Space`/`Ctrl`, `LShift`, `Home`, mouse drag).
- **2D Texture & UI Atlas Preview (`texpreview.cpp`, `ui_image*.cpp`, `ui_font_atlas.cpp`)**: centered BC1–BC7/RGBA preview, `Scale` + dimensions header, `Ctrl + MouseWheel` zoom, and `Mip Levels` status table.
- **Audio Playback & UDP Bridge**: `miniaudio` (`0.11.25`) plays Miles `.mbnk`/`.mstr` (RadAudio, BinkA, LZB, PCM) streams through Linux PipeWire/PulseAudio/ALSA (or `dummy`/`MA_NO_AUDIO=1`), and the UDP bridge listens on port `3033` (`bridge.cpp`).

### 2.4 Intentional Linux GUI Adaptations

1. **Native File/Save Dialogs**: Replaced Win32 `GetOpenFileNameA` with main-thread `SDL_ShowOpenFileDialog` / `SDL_ShowSaveFileDialog` (XDG Desktop Portal), a `zenity` CLI fallback, and headless automation overrides (`RSX_OPEN_DIALOG_PATHS`, `RSX_SAVE_DIALOG_PATH`).
2. **Live Window Drag-and-Drop**: Added `SDL_EVENT_DROP_BEGIN` / `SDL_EVENT_DROP_FILE` / `SDL_EVENT_DROP_COMPLETE` handling in `RunWindowMsgLoop()` (`src/core/main.cpp`) so containers dropped onto an open `rsx` window load directly (extending upstream's launch-only Explorer drop behavior).
3. **Linux Game Auto-Discovery (`src/core/utils/gamefinder.h`)**:
   - **Steam**: replaced Windows Registry lookup with Linux Steam root probing (`~/.local/share/Steam`, `~/.steam/steam`, `~/.steam/root`, Flatpak Steam, and `RSX_STEAM_PATH`), VDF library parsing, and case-insensitive `steamapps/common` matching for Titanfall 2 (`1237970`) and Apex Legends (`1172470`).
   - **EA App**: because EA Desktop has no native Linux registry key (`HKLM\Software\Respawn`), `GameFinder_FindAllCompatibleEAGames` accepts `RSX_EA_GAME_PATH` for Wine/Lutris installations.

---

## 3. Verification Summary

- **Automated Unit & CLI Test Suite (`tests/rsx_tests.cpp`)**: verified Oodle/RadAudio/BinkA codecs, DirectXTex PNG/DDS/BC5 normal recalculation, 44-byte LP64 `WAVEHEADER`, `RTech::StringToGuid` slash invariance, CacheDB round-trip, `ModelParsedData_t` pre-`PostLoad` lifecycle safety, all `RSXSettings_t::SetFromCLI` flags, and end-to-end `-nogui` `--list` (`txt`/`csv`) and `-export` (`--exportdir`, `--exporttypes`, `--exportfilter`, `-exportfullpaths`) subprocesses.
- **Live Game Corpus CLI Verification**: verified `-nogui` against installed Apex Legends RPak/StarPak data (`charm_algs_chameleon.rpak`) covering `--list` (`txt`, `csv`), `--depfilepath` (`adjlist`), default vs `-exportfullpaths` directory trees, `-truncatedmodelmats` / `-truncatemodelmats`, `--loadwhitelist`, and `-validate` (`0 problems, 0 warnings`).
- **Isolated `Xvfb` Visual QA (`1336x768x24`, audio muted, private `HOME`)**: captured and inspected rendered frames for the Welcome Box (with live Linux Steam Apex Legends discovery), 4-panel DockSpace (`Asset List`, `File Info`, `Scene`, `Asset Info`), 3D model + grid + `ImOGuizmo` preview, 2D `512x512` BCn texture + 10-level mip preview, `Settings` and `Logs` windows, and clean `File > Unload Files` recovery.
