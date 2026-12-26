#include <openxr/openxr.h>
#include <openxr/openxr_loader_negotiation.h>

#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include <windows.h>

#include "filter.h"

// ---------------------------------------------------------------------------
// Logging
// ---------------------------------------------------------------------------
static void logMsg(const char* fmt, ...) {
    FILE* f = nullptr;
    if (fopen_s(&f, "C:\\Users\\Public\\OpenXR3DoFLock.log", "a") == 0 && f) {
        va_list args;
        va_start(args, fmt);
        vfprintf(f, fmt, args);
        va_end(args);
        fprintf(f, "\n");
        fclose(f);
    }
}

BOOL APIENTRY DllMain(HMODULE, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        logMsg("[DLL] Process attached (PID %lu)", GetCurrentProcessId());
    }
    return TRUE;
}

// ---------------------------------------------------------------------------
// Globals
// ---------------------------------------------------------------------------
static PoseLock g_lock;

static PFN_xrGetInstanceProcAddr      g_nextGetInstanceProcAddr     = nullptr;
static PFN_xrCreateReferenceSpace     g_nextCreateReferenceSpace    = nullptr;
static PFN_xrDestroySpace             g_nextDestroySpace            = nullptr;
static PFN_xrLocateViews              g_nextLocateViews             = nullptr;
static PFN_xrLocateSpace              g_nextLocateSpace             = nullptr;
static PFN_xrEndFrame                 g_nextEndFrame                = nullptr;
static PFN_xrLocateSpaces             g_nextLocateSpaces            = nullptr;

static std::mutex g_spaceMutex;
static std::unordered_map<XrSpace, XrReferenceSpaceType> g_spaceRefType;
static std::unordered_set<XrSpace> g_viewSpaces;

static constexpr uint32_t kMaxShadowLayers = 16;
static constexpr uint32_t kMaxViewsPerLayer = 2;

static bool isViewSpace(XrSpace s) {
    std::lock_guard<std::mutex> lock(g_spaceMutex);
    return g_viewSpaces.count(s) != 0;
}

static XrVector3f viewMid(const XrView* views, uint32_t count) {
    XrVector3f mid{0.f, 0.f, 0.f};
    for (uint32_t i = 0; i < count; ++i) {
        mid.x += views[i].pose.position.x;
        mid.y += views[i].pose.position.y;
        mid.z += views[i].pose.position.z;
    }
    const float inv = 1.f / static_cast<float>(count);
    mid.x *= inv; mid.y *= inv; mid.z *= inv;
    return mid;
}

static XrVector3f projectionMid(const XrCompositionLayerProjectionView* views, uint32_t count) {
    XrVector3f mid{0.f, 0.f, 0.f};
    for (uint32_t i = 0; i < count; ++i) {
        mid.x += views[i].pose.position.x;
        mid.y += views[i].pose.position.y;
        mid.z += views[i].pose.position.z;
    }
    const float inv = 1.f / static_cast<float>(count);
    mid.x *= inv; mid.y *= inv; mid.z *= inv;
    return mid;
}

// ---------------------------------------------------------------------------
// Hooks
// ---------------------------------------------------------------------------
static XrResult XRAPI_CALL Hook_xrCreateReferenceSpace(
    XrSession session, const XrReferenceSpaceCreateInfo* createInfo, XrSpace* space) {
    XrResult r = g_nextCreateReferenceSpace(session, createInfo, space);
    if (XR_SUCCEEDED(r) && createInfo && space) {
        std::lock_guard<std::mutex> lock(g_spaceMutex);
        g_spaceRefType[*space] = createInfo->referenceSpaceType;
        if (createInfo->referenceSpaceType == XR_REFERENCE_SPACE_TYPE_VIEW)
            g_viewSpaces.insert(*space);
    }
    return r;
}

static XrResult XRAPI_CALL Hook_xrDestroySpace(XrSpace space) {
    {
        std::lock_guard<std::mutex> lock(g_spaceMutex);
        g_spaceRefType.erase(space);
        g_viewSpaces.erase(space);
    }
    return g_nextDestroySpace(space);
}

static XrResult XRAPI_CALL Hook_xrLocateViews(
    XrSession session, const XrViewLocateInfo* viewLocateInfo,
    XrViewState* viewState, uint32_t viewCapacityInput,
    uint32_t* viewCountOutput, XrView* views) {
    logMsg("[LocateViews] called");
    XrResult r = g_nextLocateViews(session, viewLocateInfo, viewState,
        viewCapacityInput, viewCountOutput, views);
    if (XR_FAILED(r) || !viewLocateInfo || !viewCountOutput || !views || *viewCountOutput == 0)
        return r;

    const XrVector3f currentMid = viewMid(views, *viewCountOutput);
    const XrVector3f lockedMid = g_lock.apply(viewLocateInfo->space, currentMid);
    const XrVector3f delta{ lockedMid.x - currentMid.x,
                            lockedMid.y - currentMid.y,
                            lockedMid.z - currentMid.z };
    if (delta.x == 0.f && delta.y == 0.f && delta.z == 0.f) return r;

    for (uint32_t i = 0; i < *viewCountOutput; ++i) {
        views[i].pose.position.x += delta.x;
        views[i].pose.position.y += delta.y;
        views[i].pose.position.z += delta.z;
    }
    return r;
}

static XrResult XRAPI_CALL Hook_xrLocateSpace(
    XrSpace space, XrSpace baseSpace, XrTime time, XrSpaceLocation* location) {
    XrResult r = g_nextLocateSpace(space, baseSpace, time, location);
    if (XR_FAILED(r) || !location) return r;
    if (!(location->locationFlags & XR_SPACE_LOCATION_POSITION_VALID_BIT)) return r;
    if (!isViewSpace(space)) return r;
    location->pose.position = g_lock.apply(baseSpace, location->pose.position);
    return r;
}

static XrResult XRAPI_CALL Hook_xrLocateSpaces(
    XrSession session, const XrSpacesLocateInfo* locateInfo, XrSpaceLocations* locations) {
    XrResult r = g_nextLocateSpaces(session, locateInfo, locations);
    if (XR_FAILED(r) || !locateInfo || !locations) return r;
    for (uint32_t i = 0; i < locations->locationCount; ++i) {
        XrSpaceLocationData& loc = locations->locations[i];
        if (!(loc.locationFlags & XR_SPACE_LOCATION_POSITION_VALID_BIT)) continue;
        if (!isViewSpace(locateInfo->spaces[i])) continue;
        loc.pose.position = g_lock.apply(locateInfo->baseSpace, loc.pose.position);
    }
    return r;
}

static XrResult XRAPI_CALL Hook_xrEndFrame(XrSession session, const XrFrameEndInfo* frameEndInfo) {
    static bool loggedEndFrame = false;
    if (!loggedEndFrame) { loggedEndFrame = true; logMsg("[EndFrame] called"); }

    if (!frameEndInfo || !frameEndInfo->layers || frameEndInfo->layerCount == 0)
        return g_nextEndFrame(session, frameEndInfo);
    if (frameEndInfo->layerCount > kMaxShadowLayers)
        return g_nextEndFrame(session, frameEndInfo);

    XrCompositionLayerProjection     projShadow[kMaxShadowLayers];
    XrCompositionLayerProjectionView viewShadow[kMaxShadowLayers][kMaxViewsPerLayer];
    const XrCompositionLayerBaseHeader* layers[kMaxShadowLayers];

    bool anyModified = false;
    const uint32_t n = frameEndInfo->layerCount;

    for (uint32_t i = 0; i < n; ++i) {
        const auto* base = frameEndInfo->layers[i];
        layers[i] = base;
        if (!base || base->type != XR_TYPE_COMPOSITION_LAYER_PROJECTION) continue;
        const auto* proj = reinterpret_cast<const XrCompositionLayerProjection*>(base);
        if (!proj->views || proj->viewCount == 0 || proj->viewCount > kMaxViewsPerLayer) continue;

        const XrVector3f currentMid = projectionMid(proj->views, proj->viewCount);
        const XrVector3f delta = g_lock.getDelta(proj->space, currentMid);
        if (delta.x == 0.f && delta.y == 0.f && delta.z == 0.f) continue;

        projShadow[i] = *proj;
        for (uint32_t j = 0; j < proj->viewCount; ++j) {
            viewShadow[i][j] = proj->views[j];
            viewShadow[i][j].pose.position.x += delta.x;
            viewShadow[i][j].pose.position.y += delta.y;
            viewShadow[i][j].pose.position.z += delta.z;
        }
        projShadow[i].views = viewShadow[i];
        layers[i] = reinterpret_cast<const XrCompositionLayerBaseHeader*>(&projShadow[i]);
        anyModified = true;
    }

    if (!anyModified) return g_nextEndFrame(session, frameEndInfo);
    XrFrameEndInfo modified = *frameEndInfo;
    modified.layers = layers;
    return g_nextEndFrame(session, &modified);
}

static XrResult XRAPI_CALL Hook_xrGetInstanceProcAddr(
    XrInstance instance, const char* name, PFN_xrVoidFunction* function) {
    if (!g_nextGetInstanceProcAddr) {
        logMsg("[GetInstanceProcAddr] ERROR: g_nextGetInstanceProcAddr is null for %s", name ? name : "(null)");
        return XR_ERROR_HANDLE_INVALID;
    }
    XrResult r = g_nextGetInstanceProcAddr(instance, name, function);
    if (XR_FAILED(r) || !function) return r;

    if      (std::strcmp(name, "xrCreateReferenceSpace") == 0) *function = reinterpret_cast<PFN_xrVoidFunction>(Hook_xrCreateReferenceSpace);
    else if (std::strcmp(name, "xrDestroySpace")         == 0) *function = reinterpret_cast<PFN_xrVoidFunction>(Hook_xrDestroySpace);
    else if (std::strcmp(name, "xrLocateViews")          == 0) { *function = reinterpret_cast<PFN_xrVoidFunction>(Hook_xrLocateViews); logMsg("[GetInstanceProcAddr] Hooked xrLocateViews"); }
    else if (std::strcmp(name, "xrLocateSpace")          == 0) *function = reinterpret_cast<PFN_xrVoidFunction>(Hook_xrLocateSpace);
    else if (std::strcmp(name, "xrEndFrame")             == 0) { *function = reinterpret_cast<PFN_xrVoidFunction>(Hook_xrEndFrame); logMsg("[GetInstanceProcAddr] Hooked xrEndFrame"); }
    else if (std::strcmp(name, "xrLocateSpaces")         == 0 && g_nextLocateSpaces)
        *function = reinterpret_cast<PFN_xrVoidFunction>(Hook_xrLocateSpaces);
    return r;
}

static XrResult XRAPI_CALL Hook_xrCreateApiLayerInstance(
    const XrInstanceCreateInfo* info,
    const XrApiLayerCreateInfo* layerInfo,
    XrInstance* instance) {
    logMsg("[CreateApiLayerInstance] called");
    if (!layerInfo || !layerInfo->nextInfo) {
        logMsg("[CreateApiLayerInstance] ERROR: layerInfo or nextInfo is null");
        return XR_ERROR_INITIALIZATION_FAILED;
    }

    g_nextGetInstanceProcAddr = layerInfo->nextInfo->nextGetInstanceProcAddr;
    if (!g_nextGetInstanceProcAddr) {
        logMsg("[CreateApiLayerInstance] ERROR: nextGetInstanceProcAddr is null");
        return XR_ERROR_INITIALIZATION_FAILED;
    }

    XrResult r;
    if (layerInfo->nextInfo->nextCreateApiLayerInstance != nullptr) {
        XrApiLayerCreateInfo nextLayerInfo = *layerInfo;
        nextLayerInfo.nextInfo = layerInfo->nextInfo->next;
        r = layerInfo->nextInfo->nextCreateApiLayerInstance(
                info, &nextLayerInfo, instance);
    } else {
        PFN_xrCreateInstance nextCreateInstance = nullptr;
        r = g_nextGetInstanceProcAddr(
                XR_NULL_HANDLE, "xrCreateInstance",
                reinterpret_cast<PFN_xrVoidFunction*>(&nextCreateInstance));
        if (XR_FAILED(r) || !nextCreateInstance) {
            logMsg("[CreateApiLayerInstance] ERROR: fallback xrCreateInstance failed");
            return XR_ERROR_INITIALIZATION_FAILED;
        }
        r = nextCreateInstance(info, instance);
    }

    if (XR_FAILED(r)) {
        logMsg("[CreateApiLayerInstance] ERROR: next layer returned %d", (int)r);
        return r;
    }

    auto grab = [&](const char* n, auto& out) {
        PFN_xrVoidFunction p = nullptr;
        if (XR_SUCCEEDED(g_nextGetInstanceProcAddr(*instance, n, &p)))
            out = reinterpret_cast<decltype(out)>(p);
    };
    grab("xrCreateReferenceSpace", g_nextCreateReferenceSpace);
    grab("xrDestroySpace",         g_nextDestroySpace);
    grab("xrLocateViews",          g_nextLocateViews);
    grab("xrLocateSpace",          g_nextLocateSpace);
    grab("xrEndFrame",             g_nextEndFrame);
    grab("xrLocateSpaces",         g_nextLocateSpaces);

    logMsg("[CreateApiLayerInstance] success, locateViews=%p endFrame=%p",
           (void*)g_nextLocateViews, (void*)g_nextEndFrame);
    return r;
}

// ---------------------------------------------------------------------------
// Negotiation
// ---------------------------------------------------------------------------
extern "C" __declspec(dllexport) XrResult XRAPI_CALL
xrNegotiateLoaderApiLayerInterface(
    const XrNegotiateLoaderInfo* loaderInfo, const char*,
    XrNegotiateApiLayerRequest* layerRequest) {
    logMsg("[Negotiate] called: loaderIF=%u..%u",
           loaderInfo ? loaderInfo->minInterfaceVersion : 0,
           loaderInfo ? loaderInfo->maxInterfaceVersion : 0);

    if (!loaderInfo || !layerRequest) return XR_ERROR_INITIALIZATION_FAILED;
    if (loaderInfo->minInterfaceVersion > XR_CURRENT_LOADER_API_LAYER_VERSION ||
        loaderInfo->maxInterfaceVersion < XR_CURRENT_LOADER_API_LAYER_VERSION) {
        logMsg("[Negotiate] ERROR: interface version mismatch");
        return XR_ERROR_INITIALIZATION_FAILED;
    }

    layerRequest->layerInterfaceVersion  = XR_CURRENT_LOADER_API_LAYER_VERSION;
    layerRequest->layerApiVersion        = XR_API_VERSION_1_0;
    layerRequest->getInstanceProcAddr    = Hook_xrGetInstanceProcAddr;
    layerRequest->createApiLayerInstance = Hook_xrCreateApiLayerInstance;

    logMsg("[Negotiate] success");
    return XR_SUCCESS;
}