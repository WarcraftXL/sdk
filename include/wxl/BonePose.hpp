// SPDX-License-Identifier: GPL-3.0-or-later
// BonePose: the wxl.m2.bone-pose service in C++.
//
//     Service<BonePose> poses;              // in the model extension's animation pass
//     WXL_BonePoseEntry entries[64];
//     WXL_BonePoseRequest request = BonePose::Make(model, boneCount, sceneTime, entries, 64);
//     const uint32_t posed = poses ? poses->Pose(request) : 0;

#pragma once

#include "wxl/Service.hpp"
#include "wxl/abi/BonePose.h"

#include <cstring>

namespace wxl
{
    /// Bone poses an animation extension publishes, which the wxl-modern-m2 extension applies. Absent when no
    /// extension publishes them.
    class BonePose
    {
    public:
        BonePose() = default;
        explicit BonePose(const WXL_BonePoseApi* api) : m_api(api) {}

        /// The C table.
        const WXL_BonePoseApi* Table() const { return m_api; }

        /// A request for the poses of a model, with room for `capacity` entries.
        static WXL_BonePoseRequest Make(const void* model, uint32_t boneCount, uint32_t time, WXL_BonePoseEntry* entries,
                                        uint32_t capacity)
        {
            WXL_BonePoseRequest request;
            std::memset(&request, 0, sizeof request);
            request.structSize = sizeof request;
            request.boneCount  = boneCount;
            request.model      = model;
            request.time       = time;
            request.entrySize  = sizeof(WXL_BonePoseEntry);
            request.entries    = entries;
            request.capacity   = capacity;
            return request;
        }

        /// Asks for the poses of the request's model; the entries written (request.count), 0 when it is not posed.
        uint32_t Pose(WXL_BonePoseRequest& request) const { return m_api->Pose(&request); }

    private:
        const WXL_BonePoseApi* m_api = nullptr;
    };

    static_assert(sizeof(WXL_BonePoseEntry) == 52, "WXL_BonePoseEntry");
}

template <>
struct wxl::ServiceTraits<wxl::BonePose>
{
    using Table                           = WXL_BonePoseApi;
    static constexpr const char* kName    = WXL_BONE_POSE_API_NAME;
    static constexpr uint32_t    kVersion = WXL_BONE_POSE_API_VERSION;
};
