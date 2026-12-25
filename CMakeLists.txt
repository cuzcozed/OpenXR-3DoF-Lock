cmake_minimum_required(VERSION 3.20)
project(OpenXR3DoFLock LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if (NOT WIN32)
    message(FATAL_ERROR "OpenXR-3DoF-Lock is Windows-only.")
endif()

include(FetchContent)
FetchContent_Declare(
    openxr_sdk_source
    GIT_REPOSITORY https://github.com/KhronosGroup/OpenXR-SDK-Source.git
    GIT_TAG        release-1.1.38
    GIT_SHALLOW    TRUE
    SOURCE_SUBDIR  _headers_only
)
FetchContent_MakeAvailable(openxr_sdk_source)

set(OPENXR_INCLUDE_DIR ${openxr_sdk_source_SOURCE_DIR}/include)

add_library(xr_layer SHARED src/layer.cpp)
set_target_properties(xr_layer PROPERTIES
    OUTPUT_NAME "XR_APILAYER_NOVENDOR_3DOF_LOCK"
    PREFIX      ""
)
target_include_directories(xr_layer PRIVATE ${OPENXR_INCLUDE_DIR} src)
target_compile_definitions(xr_layer PRIVATE XR_NO_PROTOTYPES _CRT_SECURE_NO_WARNINGS)

add_executable(panel WIN32 src/panel.cpp)
target_include_directories(panel PRIVATE src)
target_link_libraries(panel PRIVATE user32 gdi32)

if (MSVC)
    set_property(TARGET xr_layer PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    set_property(TARGET panel    PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    target_compile_options(xr_layer PRIVATE /W4 /permissive-)
    target_compile_options(panel    PRIVATE /W4 /permissive-)
endif()

configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/XR_APILAYER_NOVENDOR_3DOF_LOCK.json
    ${CMAKE_CURRENT_BINARY_DIR}/XR_APILAYER_NOVENDOR_3DOF_LOCK.json
    COPYONLY
)