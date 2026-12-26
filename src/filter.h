#pragma once
#include <openxr/openxr.h>
#include <mutex>
#include <unordered_map>
#include "shared.h"

class PoseLock {
public:
    XrVector3f apply(XrSpace baseSpace, const XrVector3f& current) {
        std::lock_guard<std::mutex> lock(m_);
        refreshLocked();
        if (!enabled_) return current;
        auto [it, inserted] = targets_.try_emplace(baseSpace, current);
        return it->second;
    }

    XrVector3f getDelta(XrSpace baseSpace, const XrVector3f& currentMid) {
        std::lock_guard<std::mutex> lock(m_);
        refreshLocked();
        if (!enabled_) return {0.f, 0.f, 0.f};
        auto it = targets_.find(baseSpace);
        if (it == targets_.end()) return {0.f, 0.f, 0.f};
        return {
            it->second.x - currentMid.x,
            it->second.y - currentMid.y,
            it->second.z - currentMid.z
        };
    }

private:
    static ControlBlock* openControlBlock() {
        HANDLE h = CreateFileMappingW(
            INVALID_HANDLE_VALUE, GetSharedMemSecurityAttributes(), PAGE_READWRITE, 0, sizeof(ControlBlock), kSharedMemName);
        if (!h) return nullptr;
        auto* block = static_cast<ControlBlock*>(
            MapViewOfFile(h, FILE_MAP_READ | FILE_MAP_WRITE,
                          0, 0, sizeof(ControlBlock)));
        CloseHandle(h);
        return block;
    }

    void refreshLocked() {
        if (!cb_) {
            cb_ = openControlBlock();
            if (cb_) cb_->layerAttached = 1;
        }
        if (!cb_) { enabled_ = false; return; }
        const bool en = cb_->enabled != 0;
        const LONG gen = cb_->generation;
        if (gen != lastGeneration_) {
            targets_.clear();
            lastGeneration_ = gen;
        }
        enabled_ = en;
    }

    std::mutex m_;
    ControlBlock* cb_ = nullptr;
    bool enabled_ = false;
    LONG lastGeneration_ = -1;
    std::unordered_map<XrSpace, XrVector3f> targets_;
};
