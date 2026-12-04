// SPDX-License-Identifier: GPL-3.0-or-later
// The draw tag: a value the model extension writes into the doodad key of a model's mesh batches (the client's
// M2Element::m_doodadKey) so that the draw knows the batch's level of detail, its fade and its mirror. A renderer
// that draws the batches itself reads the same bits. The value has no service: both sides include this header.

#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

/// The layout of the draw tag, from the least significant bit:
///   bits 0-1    level: the level of detail the batch is drawn at (0 to 3)
///   bits 2-7    gone: 1 - alpha of the model's own fade, in 63 steps (0: whole, 63: gone), the screen door's too
///   bits 8-9    role: the batch's part in a fade between two levels (0: none; the other values are the model
///               extension's)
///   bit 10      mirrored: the batch is drawn mirrored
///   bit 11      not used (0)
///   bits 12-23  mix: the share of the level shown, in 4095 steps (0 to 4095 for 0 to 1)
///   bits 24-31  mark: kTagMark
/// A key that does not carry the mark is no tag. The tag is 0 for the base level outside a fade (role none), which
/// leaves the client's draw untouched.
namespace wxl::m2::drawtag
{
    inline constexpr uint32_t kTagMark = 0xA5000000u, kTagMask = 0xFF000000u;

    inline constexpr uint32_t kLevelShift = 0, kLevelMask = 0x3;
    inline constexpr uint32_t kGoneShift = 2, kGoneMask = 0x3F;
    inline constexpr uint32_t kRoleShift = 8, kRoleMask = 0x3;
    inline constexpr uint32_t kMirrorShift = 10;
    inline constexpr uint32_t kMixShift = 12, kMixMask = 0xFFF;

    inline constexpr uint32_t kRoleNone = 0;
    inline constexpr uint32_t kGoneSteps = 63, kMixSteps = 4095;

    /// Whether a doodad key carries the mark.
    constexpr bool IsTag(uint32_t key) { return (key & kTagMask) == kTagMark; }

    /// The fields of a tag, as stored (call only on a key for which IsTag is true).
    constexpr uint32_t Level(uint32_t tag) { return tag >> kLevelShift & kLevelMask; }
    constexpr uint32_t Gone(uint32_t tag) { return tag >> kGoneShift & kGoneMask; }
    constexpr uint32_t Role(uint32_t tag) { return tag >> kRoleShift & kRoleMask; }
    constexpr bool Mirrored(uint32_t tag) { return (tag >> kMirrorShift & 1u) != 0; }
    constexpr uint32_t Mix(uint32_t tag) { return tag >> kMixShift & kMixMask; }

    /// A tag from stored fields: `level` and `role` are cut to their bits, `gone` to 6 and `mix` to 12.
    constexpr uint32_t Pack(uint32_t level, uint32_t role, uint32_t mix, bool mirrored, uint32_t gone)
    {
        return kTagMark | (mix & kMixMask) << kMixShift | (mirrored ? 1u : 0u) << kMirrorShift |
               (role & kRoleMask) << kRoleShift | (gone & kGoneMask) << kGoneShift | (level & kLevelMask) << kLevelShift;
    }

    /// The stored steps of a fraction 0 to 1 (rounded to the nearest, a value outside 0 to 1 held within it): the mix
    /// of a share of the level shown, the gone steps of 1 - alpha.
    inline uint32_t MixSteps(float share)
    {
        return static_cast<uint32_t>(std::lround(std::clamp(share, 0.0f, 1.0f) * static_cast<float>(kMixSteps)));
    }

    inline uint32_t GoneSteps(float alpha)
    {
        return static_cast<uint32_t>(std::lround((1.0f - std::clamp(alpha, 0.0f, 1.0f)) * static_cast<float>(kGoneSteps)));
    }

    /// The fractions the stored steps stand for.
    inline float MixShare(uint32_t tag) { return static_cast<float>(Mix(tag)) / static_cast<float>(kMixSteps); }
    inline float Alpha(uint32_t tag) { return 1.0f - static_cast<float>(Gone(tag)) / static_cast<float>(kGoneSteps); }

    /// The level a mesh batch is drawn at, in its element's index (M2Element::m_index): the batch's index in the low
    /// half, the level in the high one. The client's doodad hash and sort read the index, so models at one level are
    /// combined with one another, never with another level's.
    inline constexpr uint32_t kLevelIndexShift = 16;
    constexpr uint32_t LevelIndex(uint32_t batch, uint32_t level) { return batch | level << kLevelIndexShift; }
    constexpr uint32_t LevelOfIndex(uint32_t index) { return index >> kLevelIndexShift; }
}
