cmake_minimum_required(VERSION 3.20)
project(OpenXR3DoFLock LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if (NOT WIN32)
    message(FATAL_ERROR "OpenXR-3DoF-Lock is Windows-only.")
endif()

# ---------------------------------------------------------------------------
# Download the OpenXR headers directly.
#
# The generated OpenXR-SDK repo has the same include/openxr layout as
# OpenXR-SDK-Source, and its headers are what the official SDK ships.
#
# We only need:
#   openxr.h                      - core API
#   openxr_platform_defines.h     - included by openxr.h
#   openxr_loader_negotiation.h   - API layer negotiation
# ---------------------------------------------------------------------------
set(OPENXR_TAG "release-1.1.38")
set(OPENXR_INCLUDE_DIR "${CMAKE_BINARY_DIR}/openxr-include")
set(OPENXR_HEADER_DIR  "${OPENXR_INCLUDE_DIR}/openxr")
file(MAKE_DIRECTORY "${OPENXR_HEADER_DIR}")

function(download_openxr_header FILENAME)
    set(DEST "${OPENXR_HEADER_DIR}/${FILENAME}")
    if (EXISTS "${DEST}")
        return()
    endif()

    set(URL "https://raw.githubusercontent.com/KhronosGroup/OpenXR-SDK/${OPENXR_TAG}/include/openxr/${FILENAME}")
    set(MAX_ATTEMPTS 3)
    set(DOWNLOADED FALSE)

    foreach(attempt RANGE 1 ${MAX_ATTEMPTS})
        message(STATUS "Downloading OpenXR header: ${FILENAME} (attempt ${attempt}/${MAX_ATTEMPTS})")
        file(DOWNLOAD "${URL}" "${DEST}" STATUS status TLS_VERIFY ON)
        list(GET status 0 code)
        list(GET status 1 msg)

        if (code EQUAL 0 AND EXISTS "${DEST}")
            file(SIZE "${DEST}" size)
            if (size GREATER 500)
                set(DOWNLOADED TRUE)
                break()
            endif()
        endif()

        message(WARNING "Download attempt ${attempt} failed: ${msg}")
        if (attempt LESS MAX_ATTEMPTS)
            message(STATUS "Retrying in 2 seconds...")
            execute_process(COMMAND ${CMAKE_COMMAND} -E sleep 2)
        endif()
    endforeach()

    if (NOT DOWNLOADED)
        message(FATAL_ERROR
            "Failed to download ${FILENAME} after ${MAX_ATTEMPTS} attempts. "
            "Check network connectivity or retry the workflow.")
    endif()
endfunction()

download_openxr_header("openxr.h")
download_openxr_header("openxr_platform_defines.h")
download_openxr_header("openxr_loader_negotiation.h")

# Sanity checks
if (NOT EXISTS "${OPENXR_HEADER_DIR}/openxr.h")
    message(FATAL_ERROR "openxr.h not found in ${OPENXR_HEADER_DIR}")
endif()
if (NOT EXISTS "${OPENXR_HEADER_DIR}/openxr_platform_defines.h")
    message(FATAL_ERROR "openxr_platform_defines.h not found in ${OPENXR_HEADER_DIR}")
endif()
if (NOT EXISTS "${OPENXR_HEADER_DIR}/openxr_loader_negotiation.h")
    message(FATAL_ERROR "openxr_loader_negotiation.h not found in ${OPENXR_HEADER_DIR}")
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
target_link_libraries(xr_layer PRIVATE Advapi32)
target_link_libraries(panel PRIVATE user32 gdi32 Advapi32)

if (MSVC)
    set_property(TARGET xr_layer PROPERTY
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    set_property(TARGET panel    PROPERTY
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    target_compile_options(xr_layer PRIVATE /W4 /permissive-)
    target_compile_options(panel    PRIVATE /W4 /permissive-)
endif()

# Place the manifest next to the DLL in the config-specific output directory
# (build/Release, build/Debug, ...) so apps that use a relative library_path
# find the DLL regardless of which config was built.
add_custom_command(TARGET xr_layer POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_CURRENT_SOURCE_DIR}/XR_APILAYER_NOVENDOR_3DOF_LOCK.json
        $<TARGET_FILE_DIR:xr_layer>/XR_APILAYER_NOVENDOR_3DOF_LOCK.json
    COMMENT "Copying layer manifest next to DLL"
)
