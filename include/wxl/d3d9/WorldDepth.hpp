// SPDX-License-Identifier: GPL-3.0-or-later
// wxl::d3d9::world_depth: the depth range the world is drawn with, against the one on the device after it.
//
// The client draws the world under its own viewport: the outer viewport's near depth and, for the far depth, the float at
// CWorld::s_viewportMaxZ (0.94 in the stock client). It puts the outer viewport back just before the full-screen passes, so a
// pass that reads the device's viewport after the world finds the outer one (0 to 1), not the world's (0 to 0.94). The depth
// holds what the world wrote under the world's range: linearised with 0 to 1, every point of the world would read at most
// -projA / (0.94 - projB) yards away, and only the sky (the cleared 1.0) reads far. This header reads that far depth and
// does the maths of both ranges. The scene's frame (WXL_SceneFrame zMin, zMax) already carries the range it captured with.

#pragma once

#include <wxl/offsets/CWorld.hpp>

#include <cstdint>

namespace wxl::d3d9::world_depth
{
    /// The far depth of the world's viewport in the stock client.
    inline constexpr float kStockViewportMaxZ = 0.94f;

    /// The far depth the client sets for the world's viewport now (CWorld::s_viewportMaxZ). Reads client memory: call it
    /// from a hook, once the client has started.
    inline float ViewportMaxZ()
    {
        return *reinterpret_cast<const float*>(::wxl::offsets::CWorld::s_viewportMaxZ);
    }

    /// The world's depth range from the device's near depth (the outer viewport's, which the world keeps) and the world's far
    /// depth. False, with `zMin` and `zMax` left as they are, when they make no range inside 0 to 1.
    inline bool Range(float deviceZMin, float worldZMax, float& zMin, float& zMax)
    {
        if (!(worldZMax > deviceZMin) || !(worldZMax <= 1.0f) || !(deviceZMin >= 0.0f)) return false;
        zMin = deviceZMin;
        zMax = worldZMax;
        return true;
    }

    /// The world's range from the device's near depth and the client's far depth of the world (ViewportMaxZ).
    inline bool RangeFromClient(float deviceZMin, float& zMin, float& zMax)
    {
        return Range(deviceZMin, ViewportMaxZ(), zMin, zMax);
    }

    /// What the depth holds for a point `z` yards along the view axis drawn under the viewport's `zMin` to `zMax`, with the
    /// projection's terms (projA and projB of WXL_SceneFrame; D3D9's z / w = projB + projA / z).
    inline float RawOf(float z, float zMin, float zMax, float projA, float projB)
    {
        return zMin + (projB + projA / z) * (zMax - zMin);
    }

    /// The view depth in yards at a raw depth; `sky` when the range's own depth reaches 1 (0.99999 and over).
    inline float ViewDepth(float raw, float zMin, float zMax, float projA, float projB, float sky)
    {
        const float d = (raw - zMin) / (zMax - zMin);
        return d < 0.99999f ? projA / (d - projB) : sky;
    }
}
