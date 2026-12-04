// SPDX-License-Identifier: GPL-3.0-or-later
// MapLight: the wxl.maplight service in C++.
//
//     Service<MapLight> lights;
//     WXL_MapLightRows rows[44];
//     const float box[6] = { ... }, camera[3] = { ... };
//     const uint32_t n = lights ? lights->InBox(box, camera, rows, 44) : 0;

#pragma once

#include "wxl/Service.hpp"
#include "wxl/abi/MapLight.h"

namespace wxl
{
    /// The retail map's lights the wxl-modern-scene extension publishes. Absent when it is not installed.
    class MapLight
    {
    public:
        MapLight() = default;
        explicit MapLight(const WXL_MapLightApi* api) : m_api(api) {}

        /// The C table, for the members this class does not wrap.
        const WXL_MapLightApi* Table() const { return m_api; }

        /// The lights whose reach touches the world box (least corner, greatest corner), at most `max`, positions less
        /// `camera`. The best first when more reach the box than `max`.
        uint32_t InBox(const float (&box)[6], const float (&camera)[3], WXL_MapLightRows* out, uint32_t max,
                       uint32_t* reached = nullptr) const
        {
            return m_api->LightsInBox(box, camera, out, max, reached);
        }

        /// The lights of a terrain chunk's ground box, kept from one frame to the next, in the order of InBox.
        uint32_t InChunk(const float (&box)[6], const float (&camera)[3], WXL_MapLightRows* out, uint32_t max,
                         uint32_t* reached = nullptr) const
        {
            return m_api->LightsInChunk(box, camera, out, max, reached);
        }

        /// The lights nearest to `centre` within `radius` yards on each axis, the nearest first, positions less `origin`.
        uint32_t Near(const float (&centre)[3], float radius, const float (&origin)[3], WXL_MapLightRows* out, uint32_t max,
                      uint32_t* reached = nullptr) const
        {
            return m_api->LightsNear(centre, radius, origin, out, max, reached);
        }

        /// The frame's shared set around the world camera, world positions; `frame` the world frame it was made for.
        uint32_t Shared(WXL_MapLightRows* out, uint32_t max, uint32_t* frame = nullptr) const
        {
            return m_api->SharedLights(out, max, frame);
        }

        /// The map's lights reaching the world box as the file gives them; `out` null counts.
        uint32_t Lamps(const float (&box)[6], WXL_MapLightLamp* out, uint32_t max, uint32_t* reached = nullptr) const
        {
            return m_api->Lamps(box, out, max, reached);
        }

        /// What the colours are multiplied by now; 0 while the map has no lights.
        float ColourScale() const { return m_api->ColourScale(); }
        /// Changes when the map's lights are made again.
        uint32_t Generation() const { return m_api->Generation(); }
        /// Changes with each frame whose colours differ from the frame before's.
        uint32_t ColourStamp() const { return m_api->ColourStamp(); }
        /// How many lights the map has.
        uint32_t LightCount() const { return m_api->LightCount(); }

    private:
        const WXL_MapLightApi* m_api = nullptr;
    };
}

template <>
struct wxl::ServiceTraits<wxl::MapLight>
{
    using Table                           = WXL_MapLightApi;
    static constexpr const char* kName    = WXL_MAP_LIGHT_API_NAME;
    static constexpr uint32_t    kVersion = WXL_MAP_LIGHT_API_VERSION;
};
