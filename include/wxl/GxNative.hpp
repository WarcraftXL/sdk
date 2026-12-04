// SPDX-License-Identifier: GPL-3.0-or-later
// GxNative: the wxl.gxnative service in C++.
//
//     Service<GxNative> native;
//     void OnWorldRenderEnd(void* device) override
//     {
//         if (native && native->Available())
//         {
//             WXL_GxNativePass pass = GxNative::Make("wxl-modern-adt/grade", &params, sizeof params);
//             pass.flags = WXL_GX_NATIVE_READS_SCENE;
//             native->Pass(pass);  // runs after the world, before the interface
//         }
//         else { /* the Direct3D 9 way */ }
//     }

#pragma once

#include "wxl/Service.hpp"
#include "wxl/abi/GxNative.h"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace wxl
{
    /// Full-screen passes run by the renderer itself, which the wxl-host extension publishes. Present with any
    /// renderer; Available() says whether it draws the GX stream itself.
    class GxNative
    {
    public:
        GxNative() = default;
        explicit GxNative(const WXL_GxNativeApi* api) : m_api(api) {}

        /// The C table.
        const WXL_GxNativeApi* Table() const { return m_api; }

        /// True when a pass can run in this session (the renderer draws the GX stream itself and the passes are on).
        bool Available() const { return m_api->Available() != 0; }

        /// The renderer's table version: 2 and more run compute passes and keep volumes (WXL_GX_NATIVE_COMPUTE,
        /// WXL_GX_NATIVE_INPUT_VOLUME), 3 and more know the scene, 4 and more the stencil and the shared lights.
        uint32_t ApiVersion() const { return m_api->apiVersion; }

        /// A pass of `name` with its parameter block, the other members zero (the back buffer, no input, no flag).
        static WXL_GxNativePass Make(const char* name, const void* params = nullptr, uint32_t paramBytes = 0)
        {
            WXL_GxNativePass pass;
            std::memset(&pass, 0, sizeof pass);
            pass.structSize = sizeof pass;
            pass.name       = name;
            pass.params     = params;
            pass.paramBytes = paramBytes;
            return pass;
        }

        /// WXL_GX_NATIVE_OK, or why the pass was not written (LastError() then says more).
        uint32_t    Pass(const WXL_GxNativePass& pass) const { return m_api->Pass(&pass); }
        const char* LastError() const { return m_api->LastError(); }

        /// The state of the current frame.
        WXL_GxNativeFrame Frame() const
        {
            WXL_GxNativeFrame frame;
            std::memset(&frame, 0, sizeof frame);
            frame.structSize = sizeof frame;
            m_api->GetFrame(&frame);
            return frame;
        }

        /// Version 3: the world's frame block (zeros with an older renderer).
        WXL_GxNativeScene Scene() const
        {
            WXL_GxNativeScene scene;
            std::memset(&scene, 0, sizeof scene);
            scene.structSize = sizeof scene;
            if (Has(offsetof(WXL_GxNativeApi, GetScene), 3))
                m_api->GetScene(&scene);
            return scene;
        }

        /// Version 4: uploads the shared per-frame point and spot lights for native passes
        /// (WXL_GX_NATIVE_UNAVAILABLE with an older renderer).
        uint32_t SetSceneLights(const WXL_GxNativeLight* lights, uint32_t count) const
        {
            if (Has(offsetof(WXL_GxNativeApi, SetSceneLights), 4) && m_api->SetSceneLights)
                return m_api->SetSceneLights(lights, count);
            return WXL_GX_NATIVE_UNAVAILABLE;
        }

        /// Version 3: an input of kind FILE (`path` in the client's data) or SHARED_VOLUME (`name`
        /// "<extension>:<number>").
        static WXL_GxNativeInput File(const char* path, uint32_t sampler = WXL_GX_NATIVE_SAMPLER_LINEAR_CLAMP)
        {
            return WXL_GxNativeInput{ WXL_GX_NATIVE_INPUT_FILE, sampler, path, 0u };
        }

        static WXL_GxNativeInput SharedVolume(const char* name, uint32_t sampler, uint32_t expectedSize = 0)
        {
            return WXL_GxNativeInput{ WXL_GX_NATIVE_INPUT_SHARED_VOLUME, sampler, name, expectedSize };
        }

    private:
        /// Whether the table is at least `version` and its size covers the member at `offset`.
        bool Has(size_t offset, uint32_t version) const
        {
            return m_api->apiVersion >= version && m_api->structSize >= offset + sizeof(void*);
        }

        const WXL_GxNativeApi* m_api = nullptr;
    };
}

template <>
struct wxl::ServiceTraits<wxl::GxNative>
{
    using Table                           = WXL_GxNativeApi;
    static constexpr const char* kName    = WXL_GX_NATIVE_API_NAME;
    static constexpr uint32_t    kVersion = WXL_GX_NATIVE_API_MIN_VERSION; // a version 1 table serves too: ApiVersion() says more
};
