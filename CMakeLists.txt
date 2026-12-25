cmake_minimum_required(VERSION 3.20)
project(OpenXR3DoFLock LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if (NOT WIN32)
    message(FATAL_ERROR "OpenXR-3DoF-Lock is Windows-only.")
endif()

# ---------------------------------------------------------------------------
# Download OpenXR headers directly (no git clone, no FetchContent tricks)
# ---------------------------------------------------------------------------
set(OPENXR_VERSION "release-1.1.38")
set(OPENXR_ZIP     "${CMAKE_BINARY_DIR}/openxr-sdk.zip")
set(OPENXR_EXTRACT "${CMAKE_BINARY_DIR}/openxr-sdk")
set(OPENXR_INCLUDE_DIR
    "${OPENXR_EXTRACT}/OpenXR-SDK-Source-${OPENXR_VERSION}/include")

if (NOT EXISTS "${OPENXR_INCLUDE_DIR}/openxr/openxr.h")
    message(STATUS "Downloading OpenXR headers (${OPENXR_VERSION})...")
    file(DOWNLOAD
        "https://github.com/KhronosGroup/OpenXR-SDK-Source/archive/refs/tags/${OPENXR_VERSION}.zip"
        "${OPENXR_ZIP}"
        SHOW_PROGRESS
        STATUS DOWNLOAD_STATUS
        TLS_VERIFY ON
    )
    list(GET DOWNLOAD_STATUS 0 STATUS_CODE)
    list(GET DOWNLOAD_STATUS 1 STATUS_MSG)
    if (NOT STATUS_CODE EQUAL 0)
        message(FATAL_ERROR "Failed to download OpenXR headers: ${STATUS_MSG}")
    endif()
    file(ARCHIVE_EXTRACT INPUT "${OPENXR_ZIP}" DESTINATION "${OPENXR_EXTRACT}")
endif()

if (NOT EXISTS "${OPENXR_INCLUDE_DIR}/openxr/openxr.h")
    message(FATAL_ERROR "OpenXR headers not found at ${OPENXR_INCLUDE_DIR}")
endif()

# Sanity: also verify the loader negotiation header we need for the layer
if (NOT EXISTS "${OPENXR_INCLUDE_DIR}/openxr/openxr_loader_negotiation.h")
    message(FATAL_ERROR "openxr_loader_negotiation.h not found in ${OPENXR_INCLUDE_DIR}")
endif()

message(STATUS "Using OpenXR headers from: ${OPENXR_INCLUDE_DIR}")

# ---------------------------------------------------------------------------
# API layer DLL
# ---------------------------------------------------------------------------
add_library(xr_layer SHARED src/layer.cpp)
set_target_properties(xr_layer PROPERTIES
    OUTPUT_NAME "XR_APILAYER_NOVENDOR_3DOF_LOCK"
    PREFIX      ""
)
target_include_directories(xr_layer PRIVATE ${OPENXR_INCLUDE_DIR} src)
target_compile_definitions(xr_layer PRIVATE XR_NO_PROTOTYPES _CRT_SECURE_NO_WARNINGS)

# ---------------------------------------------------------------------------
# Control panel
# ---------------------------------------------------------------------------
add_executable(panel WIN32 src/panel.cpp)
target_include_directories(panel PRIVATE src)
target_link_libraries(panel PRIVATE user32 gdi32)

# ---------------------------------------------------------------------------
# Static CRT so the DLL/EXE are standalone redistributables
# ---------------------------------------------------------------------------
if (MSVC)
    set_property(TARGET xr_layer PROPERTY
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    set_property(TARGET panel    PROPERTY
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    target_compile_options(xr_layer PRIVATE /W4 /permissive-)
    target_compile_options(panel    PRIVATE /W4 /permissive-)
endif()

# Copy manifest next to the DLL
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/XR_APILAYER_NOVENDOR_3DOF_LOCK.json
    ${CMAKE_CURRENT_BINARY_DIR}/XR_APILAYER_NOVENDOR_3DOF_LOCK.json
    COPYONLY
)