#pragma once
#include <windows.h>
#include <sddl.h>

struct ControlBlock {
    volatile LONG enabled;
    volatile LONG generation;
    volatile LONG layerAttached;
};

static const wchar_t* const kSharedMemName = L"Local\\OpenXR3DoFLock_v1";

inline SECURITY_ATTRIBUTES* GetSharedMemSecurityAttributes() {
    static SECURITY_ATTRIBUTES sa{};
    static PSECURITY_DESCRIPTOR pSD = nullptr;
    static bool initialized = false;

    if (!initialized) {
        if (ConvertStringSecurityDescriptorToSecurityDescriptorW(
                L"D:(A;;FA;;;WD)S:(ML;;NW;;;LW)",
                SDDL_REVISION_1, &pSD, nullptr)) {
            sa.nLength = sizeof(SECURITY_ATTRIBUTES);
            sa.lpSecurityDescriptor = pSD;
            sa.bInheritHandle = FALSE;
            initialized = true;
        }
    }
    return initialized ? &sa : nullptr;
}
