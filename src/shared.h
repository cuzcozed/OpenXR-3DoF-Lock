#pragma once
#include <windows.h>

struct ControlBlock {
    volatile LONG enabled;
    volatile LONG generation;
    volatile LONG layerAttached;
};

static const wchar_t* const kSharedMemName = L"Local\\OpenXR3DoFLock_v1";