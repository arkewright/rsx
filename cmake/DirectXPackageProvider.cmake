# Dependency provider satisfying DirectXTex's internal find_package(directxmath)
# and find_package(directx-headers) calls from our vendored in-tree targets.

macro(rsx_provide_dependency method package_name)
    if("${method}" STREQUAL "FIND_PACKAGE")
        string(TOLOWER "${package_name}" _pkg_lower)
        if("${_pkg_lower}" STREQUAL "directxmath" AND TARGET Microsoft::DirectXMath)
            set(${package_name}_FOUND TRUE)
            set(directxmath_FOUND TRUE)
        elseif("${_pkg_lower}" STREQUAL "directx-headers" AND TARGET Microsoft::DirectX-Headers)
            set(${package_name}_FOUND TRUE)
            set(directx-headers_FOUND TRUE)
        endif()
    endif()
endmacro()

cmake_language(
    SET_DEPENDENCY_PROVIDER rsx_provide_dependency
    SUPPORTED_METHODS FIND_PACKAGE
)
