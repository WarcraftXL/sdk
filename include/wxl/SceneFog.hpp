// SPDX-License-Identifier: GPL-3.0-or-later
// SceneFog: the wxl.scene.fog service in C++.
//
//     Service<SceneFog> fog;
//     const WXL_SceneFogState state = fog ? fog->State() : WXL_SceneFogState{};
//     if (state.active) { /* state.opaqueDistance, state.density; state.colour when state.colourValid */ }

#pragma once

#include "wxl/Service.hpp"
#include "wxl/abi/SceneFog.h"

#include <cstddef>
#include <cstring>

namespace wxl
{
    /// The world's fog state the wxl-modern-scene extension publishes. Absent when it is not installed.
    class SceneFog
    {
    public:
        SceneFog() = default;
        explicit SceneFog(const WXL_SceneFogApi* api) : m_api(api) {}

        /// The C table, for the members this class does not wrap.
        const WXL_SceneFogApi* Table() const { return m_api; }

        /// The fog state of the current frame, a copy. The members a table older than this header lacks are 0.
        WXL_SceneFogState State() const
        {
            WXL_SceneFogState state;
            std::memset(&state, 0, sizeof state);
            state.structSize = sizeof state;
            m_api->GetState(&state);
            return state;
        }

        /// Whether the retail fog is the world's fog this frame.
        bool Active() const { return State().active != 0; }

    private:
        const WXL_SceneFogApi* m_api = nullptr;
    };
}

template <>
struct wxl::ServiceTraits<wxl::SceneFog>
{
    using Table                           = WXL_SceneFogApi;
    static constexpr const char* kName    = WXL_SCENE_FOG_API_NAME;
    static constexpr uint32_t    kVersion = WXL_SCENE_FOG_API_VERSION;
};
