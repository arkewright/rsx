cmake_minimum_required(VERSION 3.28)

if(NOT DEFINED CMAKE_PROJECT_TOP_LEVEL_INCLUDES)
    include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/DirectXPackageProvider.cmake")
endif()

project(rsx-linux
    VERSION 2.4.1
    DESCRIPTION "reSource Xtractor (RSX) Linux C++26 Port"
    LANGUAGES C CXX
)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(RSX_BUILD_NOGUI "Build headless CLI-only binary (defines BUILD_NOGUI)" OFF)
option(RSX_ENABLE_CURL "Enable GitHub update checks via libcurl" ON)
option(RSX_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(BUILD_TESTING "Build unit and CLI verification tests" ON)

find_package(Threads REQUIRED)
find_package(PNG REQUIRED)

add_subdirectory(src/thirdparty)

if(RSX_ENABLE_CURL)
    find_package(CURL REQUIRED)
endif()

if(NOT RSX_BUILD_NOGUI)
    find_package(SDL3 CONFIG REQUIRED)
    find_package(OpenGL REQUIRED)
endif()

file(GLOB_RECURSE RSX_CORE_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/core/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/core/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/game/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/game/*.h"
)
list(REMOVE_ITEM RSX_CORE_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/src/core/main.cpp"
)
list(APPEND RSX_CORE_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/src/thirdparty/imgui/misc/imgui_utility.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/pch.h"
)

add_library(rsx_core OBJECT ${RSX_CORE_SOURCES})
target_include_directories(rsx_core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)

target_precompile_headers(rsx_core PUBLIC
    "$<$<COMPILE_LANGUAGE:CXX>:${CMAKE_CURRENT_SOURCE_DIR}/src/pch.h>"
)

target_compile_definitions(rsx_core PUBLIC
    $<$<CONFIG:Debug>:_DEBUG>
    $<$<NOT:$<CONFIG:Debug>>:NDEBUG>
    $<$<BOOL:${RSX_BUILD_NOGUI}>:BUILD_NOGUI>
    $<$<NOT:$<BOOL:${RSX_ENABLE_CURL}>>:NO_LIBCURL>
    GL_GLEXT_PROTOTYPES
)

target_compile_options(rsx_core PUBLIC
    -msse4.2
    -fno-strict-aliasing
    -fwrapv
    -Wall
    -Wextra
    -Werror=return-type
    -Wno-multichar
    -Wno-unused-parameter
    -Wno-missing-field-initializers
)

if(RSX_ENABLE_SANITIZERS)
    target_compile_options(rsx_core PUBLIC -fsanitize=address,undefined -fno-sanitize=alignment -fno-omit-frame-pointer)
    target_link_options(rsx_core PUBLIC -fsanitize=address,undefined -fno-sanitize=alignment)
endif()

target_link_libraries(rsx_core PUBLIC
    Microsoft::DirectX-Headers
    Microsoft::DirectXMath
    Microsoft::DirectXTex
    ThirdParty::oodle
    ThirdParty::radaudio
    ThirdParty::binka
    ThirdParty::rapidjson
    ThirdParty::valvefilevdf
    ThirdParty::rad_lzb_simple
    ThirdParty::miniaudio
    ThirdParty::libopusenc
    ThirdParty::imgui
    PNG::PNG
    Threads::Threads
    ${CMAKE_DL_LIBS}
    $<$<BOOL:${RSX_ENABLE_CURL}>:CURL::libcurl>
    $<$<NOT:$<BOOL:${RSX_BUILD_NOGUI}>>:SDL3::SDL3>
    $<$<NOT:$<BOOL:${RSX_BUILD_NOGUI}>>:OpenGL::GL>
)

add_executable(rsx
    "${CMAKE_CURRENT_SOURCE_DIR}/src/core/main.cpp"
)
target_link_libraries(rsx PRIVATE rsx_core)

if(PROJECT_IS_TOP_LEVEL AND BUILD_TESTING)
    enable_testing()
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/CMakeLists.txt")
        add_subdirectory(tests)
    endif()
endif()
