// SPDX-License-Identifier: GPL-3.0-or-later
// SceneOcclusion: the wxl.scene.occlusion service in C++.
//
//     Service<SceneOcclusion> occlusion;
//     if (occlusion && occlusion->BeginFrame(view, projection) && occlusion->Hidden(min, max, channel, key)) { skip }

#pragma once

#include "wxl/Service.hpp"
#include "wxl/abi/SceneOcclusion.h"

#include <cstddef>
#include <cstring>

namespace wxl
{
    /// The occlusion the wxl-modern-scene extension publishes. Absent when it is not installed.
    class SceneOcclusion
    {
    public:
        SceneOcclusion() = default;
        explicit SceneOcclusion(const WXL_SceneOcclusionApi* api) : m_api(api) {}

        /// The C table, for the members this class does not wrap.
        const WXL_SceneOcclusionApi* Table() const { return m_api; }

        bool BeginFrame(const float view[16], const float projection[16]) const { return m_api->BeginFrame(view, projection) != 0; }
        bool Hidden(const float boxMin[3], const float boxMax[3], uint32_t channel, uint32_t key = 0) const
        {
            return m_api->TestBox(boxMin, boxMax, channel, key) != 0;
        }
        /// `count` boxes (6 floats each: min, then max) this frame's snapshot leaves out: map objects that may move or are
        /// seen through. Call it during the map object groups pass, before it ends.
        void Exclude(const float* boxes, uint32_t count) const { m_api->Exclude(boxes, count); }
        uint32_t TakeMissed(uint32_t channel, uint32_t* keys, uint32_t capacity) const { return m_api->TakeMissed(channel, keys, capacity); }
        WXL_OcclusionStats Stats() const
        {
            WXL_OcclusionStats stats;
            std::memset(&stats, 0, sizeof stats);
            stats.structSize = sizeof stats;
            m_api->GetStats(&stats, 0u);
            return stats;
        }
        void DebugBox(const float boxMin[3], const float boxMax[3], uint32_t argb) const { m_api->DebugBox(boxMin, boxMax, argb); }
        void GpuTimerBegin(uint32_t slot) const { m_api->GpuTimerBegin(slot); }
        void GpuTimerEnd(uint32_t slot) const { m_api->GpuTimerEnd(slot); }

    private:
        const WXL_SceneOcclusionApi* m_api = nullptr;
    };
}

template <>
struct wxl::ServiceTraits<wxl::SceneOcclusion>
{
    using Table                           = WXL_SceneOcclusionApi;
    static constexpr const char* kName    = WXL_SCENE_OCCLUSION_API_NAME;
    static constexpr uint32_t    kVersion = WXL_SCENE_OCCLUSION_API_VERSION;
};
