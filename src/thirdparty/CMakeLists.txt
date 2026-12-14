# Third-party dependency normalization: one canonical target per dependency.

find_package(PkgConfig REQUIRED)
find_package(Threads REQUIRED)
find_package(PNG REQUIRED)

# 1. DirectX-Headers, DirectXMath, and DirectXTex (vendored upstream Microsoft MIT trees)
set(DXHEADERS_BUILD_TEST OFF CACHE BOOL "" FORCE)
set(DXHEADERS_INSTALL ON CACHE BOOL "" FORCE)
set(DXHEADERS_BUILD_GOOGLE_TEST OFF CACHE BOOL "" FORCE)
add_subdirectory(directx-headers EXCLUDE_FROM_ALL)

set(BUILD_XDSP OFF CACHE BOOL "" FORCE)
set(BUILD_SHMATH OFF CACHE BOOL "" FORCE)
add_subdirectory(directxmath EXCLUDE_FROM_ALL)
target_include_directories(DirectXMath SYSTEM INTERFACE
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/sal_compat>"
)
if(NOT TARGET Microsoft::DirectXMath)
    add_library(Microsoft::DirectXMath ALIAS DirectXMath)
endif()

set(BUILD_TOOLS OFF CACHE BOOL "" FORCE)
set(BUILD_SAMPLE OFF CACHE BOOL "" FORCE)
set(BUILD_DX11 OFF CACHE BOOL "" FORCE)
set(BUILD_DX12 OFF CACHE BOOL "" FORCE)
set(BC_USE_OPENMP ON CACHE BOOL "" FORCE)
set(ENABLE_LIBPNG_SUPPORT ON CACHE BOOL "" FORCE)
add_subdirectory(directxtex EXCLUDE_FROM_ALL)
target_include_directories(DirectXTex SYSTEM PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/directxtex/Auxiliary>"
)
if(NOT TARGET Microsoft::DirectXTex)
    add_library(Microsoft::DirectXTex ALIAS DirectXTex)
endif()

# 2. Prebuilt Linux x86_64 PIC static libraries copied from UnrealEngine
add_library(thirdparty_oodle STATIC IMPORTED GLOBAL)
set_target_properties(thirdparty_oodle PROPERTIES
    IMPORTED_LOCATION "${CMAKE_CURRENT_SOURCE_DIR}/oodle/liboo2corelinux64.a"
    INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/oodle"
    INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/oodle"
)
add_library(ThirdParty::oodle ALIAS thirdparty_oodle)

add_library(thirdparty_radaudio STATIC IMPORTED GLOBAL)
set_target_properties(thirdparty_radaudio PROPERTIES
    IMPORTED_LOCATION "${CMAKE_CURRENT_SOURCE_DIR}/radaudio/libradaudio_decoder_linux64.a"
    INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/radaudio"
    INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/radaudio"
    INTERFACE_COMPILE_DEFINITIONS "RADA_WRAP=UERA"
    INTERFACE_LINK_LIBRARIES "m"
)
add_library(ThirdParty::radaudio ALIAS thirdparty_radaudio)

add_library(thirdparty_binka STATIC IMPORTED GLOBAL)
set_target_properties(thirdparty_binka PROPERTIES
    IMPORTED_LOCATION "${CMAKE_CURRENT_SOURCE_DIR}/binka/libbinka_ue_decode_lnx64_static.a"
    INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/binka"
    INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/binka"
)
add_library(ThirdParty::binka ALIAS thirdparty_binka)

# 3. Header-only vendored libraries
add_library(thirdparty_rapidjson INTERFACE)
target_include_directories(thirdparty_rapidjson SYSTEM INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}"
)
add_library(ThirdParty::rapidjson ALIAS thirdparty_rapidjson)

add_library(thirdparty_valvefilevdf INTERFACE)
target_include_directories(thirdparty_valvefilevdf SYSTEM INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}"
)
add_library(ThirdParty::valvefilevdf ALIAS thirdparty_valvefilevdf)

# 4. Pure C vendored libraries
add_library(thirdparty_rad_lzb_simple STATIC
    "${CMAKE_CURRENT_SOURCE_DIR}/rad_lzb_simple/rad_lzb_simple.c"
)
target_include_directories(thirdparty_rad_lzb_simple SYSTEM PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
)
target_compile_options(thirdparty_rad_lzb_simple PRIVATE -w)
add_library(ThirdParty::rad_lzb_simple ALIAS thirdparty_rad_lzb_simple)

add_library(thirdparty_miniaudio STATIC
    "${CMAKE_CURRENT_SOURCE_DIR}/miniaudio/miniaudio.c"
)
target_include_directories(thirdparty_miniaudio SYSTEM PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
)
target_compile_options(thirdparty_miniaudio PRIVATE -w)
target_link_libraries(thirdparty_miniaudio PUBLIC
    Threads::Threads
    ${CMAKE_DL_LIBS}
    m
)
add_library(ThirdParty::miniaudio ALIAS thirdparty_miniaudio)

pkg_check_modules(OPUS REQUIRED IMPORTED_TARGET opus)
add_library(thirdparty_libopusenc STATIC
    "${CMAKE_CURRENT_SOURCE_DIR}/libopusenc/src/ogg_packer.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/libopusenc/src/opus_header.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/libopusenc/src/opusenc.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/libopusenc/src/picture.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/libopusenc/src/random.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/libopusenc/src/resample.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/libopusenc/src/unicode_support.c"
)
target_include_directories(thirdparty_libopusenc SYSTEM PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/libopusenc/include"
)
target_include_directories(thirdparty_libopusenc PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/libopusenc/src"
)
target_compile_definitions(thirdparty_libopusenc PRIVATE
    HAVE_SYS_RANDOM_H=1
    HAVE_GETRANDOM=1
    HAVE_CLOCK_GETTIME=1
)
target_compile_options(thirdparty_libopusenc PRIVATE -w)
target_link_libraries(thirdparty_libopusenc PUBLIC
    PkgConfig::OPUS
    m
)
add_library(ThirdParty::libopusenc ALIAS thirdparty_libopusenc)

# 5. Dear ImGui 1.92.5 WIP + ImPlot (+ SDL3 + OpenGL3 backends when GUI enabled)
set(IMGUI_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/imgui/imgui.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/imgui/imgui_demo.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/imgui/imgui_draw.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/imgui/imgui_tables.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/imgui/imgui_widgets.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/imgui/implot/implot.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/imgui/implot/implot_demo.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/imgui/implot/implot_items.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/imgui/misc/cpp/imgui_stdlib.cpp"
)

if(NOT RSX_BUILD_NOGUI)
    find_package(SDL3 CONFIG REQUIRED)
    find_package(OpenGL REQUIRED)
    list(APPEND IMGUI_SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/imgui/backends/imgui_impl_sdl3.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/imgui/backends/imgui_impl_opengl3.cpp"
    )
endif()

add_library(thirdparty_imgui STATIC ${IMGUI_SOURCES})
target_include_directories(thirdparty_imgui SYSTEM PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/imgui"
    "${CMAKE_CURRENT_SOURCE_DIR}"
)
target_compile_options(thirdparty_imgui PRIVATE -w)
if(NOT RSX_BUILD_NOGUI)
    target_link_libraries(thirdparty_imgui PUBLIC
        SDL3::SDL3
        OpenGL::GL
    )
endif()
add_library(ThirdParty::imgui ALIAS thirdparty_imgui)
