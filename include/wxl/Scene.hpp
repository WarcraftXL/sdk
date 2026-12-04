// SPDX-License-Identifier: GPL-3.0-or-later
// Scene: the wxl.scene service in C++.
//
//     Service<Scene> scene;
//     void OnLiquidRender(const LiquidRenderArgs&) override
//     {
//         if (scene && scene->Valid()) { /* bind scene->DepthTexture() to a sampler with point filtering */ }
//     }

#pragma once

#include "wxl/Service.hpp"
#include "wxl/abi/Scene.h"

#include <cstddef>
#include <cstring>

namespace wxl
{
    /// The world's depth and normals the wxl-modern-scene extension publishes. Absent when it is not installed.
    class Scene
    {
    public:
        Scene() = default;
        explicit Scene(const WXL_SceneApi* api) : m_api(api) {}

        /// The C table, for the members this class does not wrap.
        const WXL_SceneApi* Table() const { return m_api; }

        /// The state of the current frame; Valid() on the result tells whether the textures can be read.
        WXL_SceneFrame Frame() const
        {
            WXL_SceneFrame frame;
            std::memset(&frame, 0, sizeof frame);
            frame.structSize = sizeof frame;
            m_api->GetFrame(&frame);
            return frame;
        }
        bool Valid() const { return Frame().valid != 0; }

        /// The IDirect3DTexture9* (INTZ) of the world's depth, or null. Not AddRef'd.
        void* DepthTexture() const { return m_api->GetDepthTexture(); }
        /// The IDirect3DTexture9* of the view-space normals (made now if they are not yet), or null. Not AddRef'd.
        void* NormalTexture() const { return m_api->GetNormalTexture(); }
        bool  CaptureNormals() const { return m_api->CaptureNormals() != 0; }

        float LinearizeDepth(float raw) const { return m_api->LinearizeDepth(raw); }
        bool  ViewPosition(float u, float v, float raw, float out[3]) const { return m_api->ViewPosition(u, v, raw, out) != 0; }

        /// The table has the horizon budget (SetHorizonBudget, GetHorizonBudget).
        bool CanHorizonBudget() const
        {
            return Has(offsetof(WXL_SceneApi, SetHorizonBudget)) && Has(offsetof(WXL_SceneApi, GetHorizonBudget)) &&
                   m_api->SetHorizonBudget && m_api->GetHorizonBudget;
        }
        /// For the extension that draws the horizon list: the map object groups that draw holds in one frame (0: no
        /// bound). False, and nothing set, when the table has no horizon budget.
        bool SetHorizonBudget(uint32_t maxGroups) const
        {
            if (!CanHorizonBudget()) return false;
            m_api->SetHorizonBudget(maxGroups);
            return true;
        }
        /// For a producer of the horizon list: the groups the draw holds in one frame (0: no bound);
        /// WXL_SCENE_HORIZON_CLIENT_GROUPS until someone sets it, and when the table has no horizon budget.
        uint32_t HorizonBudget() const { return CanHorizonBudget() ? m_api->GetHorizonBudget() : WXL_SCENE_HORIZON_CLIENT_GROUPS; }

    private:
        bool Has(std::size_t member) const { return m_api && m_api->structSize >= member + sizeof(void*); }

        const WXL_SceneApi* m_api = nullptr;
    };
}

template <>
struct wxl::ServiceTraits<wxl::Scene>
{
    using Table                           = WXL_SceneApi;
    static constexpr const char* kName    = WXL_SCENE_API_NAME;
    static constexpr uint32_t    kVersion = WXL_SCENE_API_VERSION;
};
