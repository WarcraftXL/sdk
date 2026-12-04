// SPDX-License-Identifier: GPL-3.0-or-later
// The way a model, a map object group or a terrain chunk goes from one LOD level to the next, device-free and shared by
// the extensions that draw them: the level shown is a number with a fraction (2.25: a quarter of level 3's pixels, three
// quarters of level 2's, as an ordered dither draws them), set by the distance across a band below each level's start,
// as the client fades a doodad out by its distance (alpha falls from 1 to 0 across fadeRange past fadeDistMin,
// CWorldScene::AddDoodadDefModelToModelScene, client address 0x00791CB0), and moved toward it at most one level a fade's
// length, so a jump (a level ready late, a zoom) still fades over time. The distance is taken from the point the camera
// turns round (CWorldScene::camTarget, the target CWorldScene::Update is given, client address 0x00795400) less the
// camera's distance from it, which the camera turning round that point does not change.

#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace wxl::lod::blend
{
    inline constexpr uint32_t kMaxLevels = 8; ///< the base included

    // The ordered dither's thresholds run from 0.5/16 to 15.5/16: a share at or under the first keeps no pixel of the
    // level coming in, one over the last none of the level going out.
    inline constexpr float kFirstThreshold = 0.5f / 16.0f, kLastThreshold = 15.5f / 16.0f;

    /// The whole level under a level with a fraction, held within the levels there are.
    inline uint32_t Whole(float level)
    {
        return static_cast<uint32_t>(std::clamp(std::floor(level), 0.0f, static_cast<float>(kMaxLevels - 1)));
    }

    /// The camera's distance from the point it turns round as the levels read it: down at most `fall` and up at most
    /// `rise` yards a second (0: at once), so a camera a wall pulls in and lets out, or a zoom, moves the distance of every
    /// level at that pace and not in one frame.
    inline float HoldOrbit(float held, float orbit, float seconds, float fall, float rise)
    {
        orbit = std::max(orbit, 0.0f);
        seconds = std::max(seconds, 0.0f);
        if (held > orbit)
            return fall > 0.0f ? std::max(orbit, held - fall * seconds) : orbit;
        return rise > 0.0f ? std::min(orbit, held + rise * seconds) : orbit;
    }

    /// The distance a level is chosen by: `orbit` on and the held orbit within `maxOrbit` (the client's zoom at most), the
    /// distance from the point the camera turns round (`player`) less it (the nearest the camera comes to the object
    /// whichever way it turns round the player, the camera's distance being at least that: the triangle inequality); else
    /// (a camera away from the player, or `orbit` off) the nearer of the camera's and the player's distances. Never below 0.
    inline float ViewDistance(float player, float camera, float heldOrbit, float maxOrbit, bool orbit)
    {
        if (orbit && heldOrbit <= maxOrbit)
            return std::max(player - heldOrbit, 0.0f);
        return std::max(std::min(camera, player), 0.0f);
    }

    /// The width of the band below a level's `start` the level comes in across: the larger of `yards` and `share` x the
    /// start, never wider than the gap to the level below's start (`below`, 0 for level 1), never below 0.
    inline float BandWidth(float start, float below, float yards, float share)
    {
        const float width = std::max(std::max(yards, 0.0f), std::max(share, 0.0f) * start);
        return std::max(std::min(width, start - below), 0.0f);
    }

    /// The level the distance asks for, with its fraction: each level L (1 up to the last) adds its share of its band
    /// from `start` less `width` up to `start` (0 below, 1 past its start). A level of no band is a step, kept down to
    /// `hysteresis` x its start once shown (`shown`, the level shown now).
    inline float Target(const float* starts, const float* widths, uint32_t levels, float distance, float hysteresis,
                        float shown)
    {
        levels = std::min(levels, kMaxLevels);
        float level = 0.0f;
        for (uint32_t l = 1; l < levels; ++l)
        {
            const float start = starts[l - 1], width = widths[l - 1];
            if (width > 0.0f)
                level += std::clamp((distance - (start - width)) / width, 0.0f, 1.0f);
            else
                level += distance > start || (shown >= static_cast<float>(l) && distance > hysteresis * start) ? 1.0f : 0.0f;
        }
        return level;
    }

    /// The level shown, over the frames.
    struct Shown
    {
        float level = 0.0f;
        int8_t way = 0;       ///< the way it last moved (1 up, -1 down) while between two levels
        bool waiting = false; ///< its last step was held back by a level not ready
    };

    /// What a frame's step did.
    struct Moved
    {
        bool snapped = false;        ///< taken at once (first sight, or no fade)
        bool started = false;        ///< left a whole level
        bool ended = false;          ///< reached a whole level
        bool reversed = false;       ///< turned round between two levels
        bool timed = false;          ///< held back by the fade's pace (the distance moved faster than a level a fade)
        bool held = false;           ///< held back by a level not ready
        bool cut = false;            ///< a level shown could no longer be drawn: dropped at once
        bool late = false;           ///< a level it waited for came ready: from here it catches up at the fade's pace
        float lateGap = 0.0f;        ///< ... the levels between the level shown and the target then (the jump it makes)
    };

    /// The frame's step toward `target`. `ready` bit L: level L can be drawn (the base always can; a level the shown one
    /// passes through has to be). `rate`: levels a second (1 / the fade's seconds; 0 or less: at once). `snap`: taken at
    /// once whatever the rate (an object not seen just before: nothing on screen to fade from).
    inline Moved Step(Shown& s, float target, uint32_t ready, float seconds, float rate, bool snap)
    {
        Moved m;
        ready |= 1;
        // The levels shown have to be drawable: a level that can no longer be is left at once for the nearest lower one.
        uint32_t lo = Whole(s.level);
        if (!(ready >> lo & 1))
        {
            while (lo && !(ready >> lo & 1))
                --lo;
            s.level = static_cast<float>(lo), s.way = 0, m.cut = true;
        }
        else if (s.level > static_cast<float>(lo) && !(ready >> (lo + 1) & 1))
        {
            s.level = static_cast<float>(lo), s.way = 0, m.cut = true;
        }
        // How far it may go this frame: through the ready levels next to it, up and down.
        uint32_t up = lo, down = lo;
        while (up + 1 < kMaxLevels && (ready >> (up + 1) & 1))
            ++up;
        while (down && (ready >> (down - 1) & 1))
            --down;
        const float goal = std::clamp(target, static_cast<float>(down), static_cast<float>(up));
        m.held = goal != target;
        const float from = s.level;
        if (s.waiting && !m.held)
            m.late = true, m.lateGap = std::fabs(goal - from);
        s.waiting = m.held;
        if (snap || !(rate > 0.0f))
        {
            s.level = goal;
            m.snapped = snap && goal != from;
        }
        else
        {
            const float most = rate * std::max(seconds, 0.0f), gap = goal - from;
            if (std::fabs(gap) <= most)
                s.level = goal;
            else
                s.level = from + (gap > 0.0f ? most : -most), m.timed = true;
        }
        const bool wasWhole = from == std::floor(from), whole = s.level == std::floor(s.level);
        m.started = wasWhole && !whole;
        m.ended = !wasWhole && whole;
        const int8_t way = s.level > from ? 1 : s.level < from ? -1 : 0;
        m.reversed = way && s.way && way != s.way && !wasWhole;
        if (whole)
            s.way = 0;
        else if (way)
            s.way = way;
        return m;
    }

    /// What a level shown draws: `lo` alone, or `lo` and `hi` = lo + 1, `mix` the share of `hi`'s pixels. A share under
    /// the dither's first threshold draws `lo` alone, over its last `hi` alone (the same pixels: the dither keeps none of
    /// the other level then).
    struct Pair
    {
        uint32_t lo = 0, hi = 0;
        float mix = 0.0f;
        bool both = false;
    };

    inline Pair PairOf(float level)
    {
        Pair p;
        const uint32_t lo = Whole(std::max(level, 0.0f));
        const float mix = std::max(level, 0.0f) - static_cast<float>(lo);
        if (mix <= kFirstThreshold || lo + 1 >= kMaxLevels)
            p.lo = p.hi = lo;
        else if (mix > kLastThreshold)
            p.lo = p.hi = lo + 1, p.mix = 1.0f;
        else
            p.lo = lo, p.hi = lo + 1, p.mix = mix, p.both = true;
        return p;
    }

    /// The levels a step may want held this frame: those the level shown and the target draw or pass through next (bit L).
    inline uint32_t Needed(float shown, float target)
    {
        const uint32_t lo = Whole(std::min(shown, target));
        const uint32_t hi = std::min<uint32_t>(static_cast<uint32_t>(std::max(std::ceil(std::max(shown, target)), 0.0f)),
                                               kMaxLevels - 1);
        uint32_t mask = 0;
        for (uint32_t l = lo; l <= hi; ++l)
            mask |= 1u << l;
        return mask;
    }

    /// The levels the distance asks for anywhere within `yards` of `distance` (bit L): asked for before the band reaches
    /// them, so a level is ready when its band starts instead of the level below holding on and then catching up.
    inline uint32_t Ahead(const float* starts, const float* widths, uint32_t levels, float distance, float yards,
                          float hysteresis, float shown)
    {
        yards = std::max(yards, 0.0f);
        return Needed(Target(starts, widths, levels, std::max(distance - yards, 0.0f), hysteresis, shown),
                      Target(starts, widths, levels, distance + yards, hysteresis, shown));
    }
}
