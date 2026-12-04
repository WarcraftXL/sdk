// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-lod-blend-check.exe: the LOD blend on made-up walks: the camera's orbit held, the distance the camera turning
// round the player does not change, the bands, the level shown at the player's pace and at the fade's, first sight,
// levels not ready, the pair drawn.

#include "wxl/lod/Blend.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>

namespace
{
    int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    namespace blend = wxl::lod::blend;

    void Orbit()
    {
        CHECK(blend::HoldOrbit(5.0f, 15.0f, 0.016f, 8.33f, 0.0f) == 15.0f);                    // out, no rise: at once
        CHECK(std::fabs(blend::HoldOrbit(5.0f, 15.0f, 0.5f, 8.33f, 8.33f) - 9.165f) < 1e-4f);  // out: 8.33 yards a second
        CHECK(blend::HoldOrbit(5.0f, 6.0f, 0.5f, 8.33f, 8.33f) == 6.0f);                       // never past the orbit
        CHECK(std::fabs(blend::HoldOrbit(15.0f, 5.0f, 0.5f, 8.33f, 8.33f) - 10.835f) < 1e-4f); // in: 8.33 yards a second
        CHECK(blend::HoldOrbit(15.0f, 5.0f, 0.5f, 0.0f, 8.33f) == 5.0f);                       // no fall: as it is
        CHECK(blend::ViewDistance(60.0f, 47.0f, 15.0f, 50.0f, true) == 45.0f);
        CHECK(blend::ViewDistance(10.0f, 3.0f, 15.0f, 50.0f, true) == 0.0f);
        CHECK(blend::ViewDistance(60.0f, 47.0f, 80.0f, 50.0f, true) == 47.0f);           // a camera away: its own
        CHECK(blend::ViewDistance(60.0f, 47.0f, 15.0f, 50.0f, false) == 47.0f);

        // The camera turned round a still player at 15 yards, an object 60 yards away: the nearer of the two distances
        // moves by up to the orbit, the player's less the orbit not at all.
        float lo = 1e9f, hi = 0.0f;
        bool same = true;
        for (int a = 0; a < 360; ++a)
        {
            const float r = static_cast<float>(a) * 3.14159265f / 180.0f;
            const float cx = 15.0f * std::cos(r), cy = 15.0f * std::sin(r);
            const float camera = std::sqrt((60.0f - cx) * (60.0f - cx) + cy * cy);
            const float nearer = blend::ViewDistance(60.0f, camera, 15.0f, 50.0f, false);
            lo = std::min(lo, nearer), hi = std::max(hi, nearer);
            same = same && blend::ViewDistance(60.0f, camera, 15.0f, 50.0f, true) == 45.0f;
        }
        CHECK(same && hi - lo > 14.9f);
    }

    void Bands()
    {
        CHECK(blend::BandWidth(40.0f, 0.0f, 3.0f, 0.1f) == 4.0f && blend::BandWidth(40.0f, 0.0f, 5.0f, 0.1f) == 5.0f);
        CHECK(blend::BandWidth(80.0f, 75.0f, 3.0f, 0.2f) == 5.0f);   // no wider than the gap to the level below
        CHECK(blend::BandWidth(40.0f, 0.0f, 0.0f, 0.0f) == 0.0f && blend::BandWidth(40.0f, 0.0f, -2.0f, -1.0f) == 0.0f);
        const float starts[3] = {40.0f, 80.0f, 140.0f}, widths[3] = {4.0f, 8.0f, 14.0f};
        CHECK(blend::Target(starts, widths, 4, 30.0f, 0.85f, 0.0f) == 0.0f);
        CHECK(blend::Target(starts, widths, 4, 38.0f, 0.85f, 0.0f) == 0.5f);
        CHECK(blend::Target(starts, widths, 4, 40.0f, 0.85f, 0.0f) == 1.0f);
        CHECK(blend::Target(starts, widths, 4, 78.0f, 0.85f, 0.0f) == 1.75f);
        CHECK(blend::Target(starts, widths, 4, 500.0f, 0.85f, 0.0f) == 3.0f && blend::Target(starts, widths, 3, 500.0f, 0.85f, 0.0f) == 2.0f);
        // No band: a step at the start, kept down to the hysteresis once shown.
        const float none[3] = {};
        CHECK(blend::Target(starts, none, 4, 41.0f, 0.85f, 0.0f) == 1.0f && blend::Target(starts, none, 4, 39.0f, 0.85f, 0.0f) == 0.0f);
        CHECK(blend::Target(starts, none, 4, 35.0f, 0.85f, 1.0f) == 1.0f && blend::Target(starts, none, 4, 33.0f, 0.85f, 1.0f) == 0.0f);
    }

    void Steps()
    {
        blend::Shown s;
        blend::Moved m = blend::Step(s, 2.5f, 0b1111, 0.016f, 1.0f / 0.6f, true);   // first sight: at once
        CHECK(m.snapped && s.level == 2.5f && !m.timed);
        s = {};
        m = blend::Step(s, 1.0f, 0b11, 0.3f, 1.0f / 0.6f, false);   // a jump: half a level in 0.3 s
        CHECK(m.started && m.timed && std::fabs(s.level - 0.5f) < 1e-6f);
        m = blend::Step(s, 1.0f, 0b11, 0.31f, 1.0f / 0.6f, false);
        CHECK(m.ended && s.level == 1.0f);
        m = blend::Step(s, 0.5f, 0b11, 0.31f, 1.0f / 0.6f, false);   // turned back, within the pace: followed
        CHECK(m.started && !m.timed && s.level == 0.5f && s.way == -1);
        m = blend::Step(s, 0.75f, 0b11, 0.31f, 1.0f / 0.6f, false);
        CHECK(m.reversed && s.level == 0.75f);
        // A level not ready: held below it, then gone on once it is.
        s = {};
        m = blend::Step(s, 1.5f, 0b01, 0.016f, 1.0f / 0.6f, false);
        CHECK(m.held && s.level == 0.0f);
        m = blend::Step(s, 1.5f, 0b111, 0.016f, 1.0f / 0.6f, false);
        CHECK(!m.held && m.timed && m.late && m.lateGap == 1.5f && s.level > 0.0f && s.level < 0.03f);
        m = blend::Step(s, 1.5f, 0b111, 0.016f, 1.0f / 0.6f, false);
        CHECK(!m.late);
        // Between levels 1 and 2 and level 2 gone: back to 1 at once.
        s.level = 1.5f;
        m = blend::Step(s, 1.5f, 0b011, 0.016f, 1.0f / 0.6f, false);
        CHECK(m.cut && s.level == 1.0f);
        // No pace: at once, never counted as first sight.
        s = {};
        m = blend::Step(s, 2.0f, 0b111, 0.016f, 0.0f, false);
        CHECK(!m.snapped && s.level == 2.0f);
    }

    void Pairs()
    {
        blend::Pair p = blend::PairOf(2.0f);
        CHECK(!p.both && p.lo == 2 && p.hi == 2);
        p = blend::PairOf(2.25f);
        CHECK(p.both && p.lo == 2 && p.hi == 3 && p.mix == 0.25f);
        p = blend::PairOf(2.0f + 0.5f / 16.0f);   // no pixel of level 3 yet: level 2 alone
        CHECK(!p.both && p.lo == 2);
        p = blend::PairOf(2.99f);                 // no pixel of level 2 left: level 3 alone
        CHECK(!p.both && p.lo == 3 && p.hi == 3);
        CHECK(blend::Needed(1.0f, 1.0f) == 0b10 && blend::Needed(1.5f, 1.5f) == 0b110 && blend::Needed(0.0f, 2.5f) == 0b1111);
        CHECK(blend::Needed(3.0f, 0.5f) == 0b1111);
        // Asked for ahead: 10 yards before level 1's band (34 to 40) reaches the model, and level 2's from 58 yards.
        const float starts[3] = {40.0f, 80.0f, 140.0f}, widths[3] = {6.0f, 12.0f, 21.0f};
        CHECK(blend::Ahead(starts, widths, 4, 23.0f, 10.0f, 0.85f, 0.0f) == 0b1);
        CHECK(blend::Ahead(starts, widths, 4, 25.0f, 10.0f, 0.85f, 0.0f) == 0b11);
        CHECK(blend::Ahead(starts, widths, 4, 59.0f, 10.0f, 0.85f, 1.0f) == 0b110);
        CHECK(blend::Ahead(starts, widths, 4, 59.0f, 0.0f, 0.85f, 1.0f) == 0b10);
    }

    /// Walked away and back at 7 yards a second (the client's run), 60 frames a second, the distance bands of a model at
    /// 40 / 80 / 140 yards: never held back by the fade's pace (each band crossed slower than a level a fade), every level
    /// reached and left once each way, never more than two levels drawn. Then the same walk with each level ready 0.5 s
    /// after it is first asked for: asked for ahead (10 yards), no level comes late; asked for at its band, every one
    /// does, the level shown jumping to catch up.
    void Walk()
    {
        const float starts[3] = {40.0f, 80.0f, 140.0f};
        float widths[3];
        for (int l = 0; l < 3; ++l)
            widths[l] = blend::BandWidth(starts[l], l ? starts[l - 1] : 0.0f, 3.0f, 0.15f);
        blend::Shown s;
        uint32_t timed = 0, started = 0, ended = 0;
        const float dt = 1.0f / 60.0f;
        for (int f = 0; f < 4000; ++f)
        {
            const float t = static_cast<float>(f) * dt;
            const float d = t < 30.0f ? 20.0f + 7.0f * std::min(t, 20.0f) : 160.0f - 7.0f * std::min(t - 30.0f, 20.0f);
            const blend::Moved m = blend::Step(s, blend::Target(starts, widths, 4, d, 0.85f, s.level), 0b1111, dt, 1.0f / 0.6f, f == 0);
            timed += m.timed, started += m.started, ended += m.ended;
            const blend::Pair p = blend::PairOf(s.level);
            CHECK(!p.both || p.hi == p.lo + 1);
        }
        CHECK(timed == 0 && started == 6 && ended == 6 && s.level == 0.0f);

        for (const float ahead : {10.0f, 0.0f})
        {
            s = {};
            uint32_t ready = 1, late = 0;
            float asked[4] = {-1.0f, -1.0f, -1.0f, -1.0f};
            for (int f = 0; f < 4000; ++f)
            {
                const float t = static_cast<float>(f) * dt;
                const float d = t < 30.0f ? 20.0f + 7.0f * std::min(t, 20.0f) : 160.0f - 7.0f * std::min(t - 30.0f, 20.0f);
                const float target = blend::Target(starts, widths, 4, d, 0.85f, s.level);
                const uint32_t want = blend::Needed(s.level, target) | blend::Ahead(starts, widths, 4, d, ahead, 0.85f, s.level);
                for (uint32_t l = 1; l < 4; ++l)
                {
                    if ((want >> l & 1) && asked[l] < 0.0f)
                        asked[l] = t;
                    if (asked[l] >= 0.0f && t - asked[l] >= 0.5f)
                        ready |= 1u << l;
                }
                late += blend::Step(s, target, ready, dt, 1.0f / 0.6f, f == 0).late;
            }
            CHECK(ahead > 0.0f ? late == 0 : late == 3);
        }

        // A player standing still in a band, the camera turning round him: the level shown does not move.
        s = {};
        bool still = true;
        float first = -1.0f;
        for (int f = 0; f < 720; ++f)
        {
            const float r = static_cast<float>(f) * 3.14159265f / 180.0f;
            const float camera = std::sqrt((53.0f - 15.0f * std::cos(r)) * (53.0f - 15.0f * std::cos(r)) + 225.0f * std::sin(r) * std::sin(r));
            const float d = blend::ViewDistance(53.0f, camera, 15.0f, 50.0f, true);
            blend::Step(s, blend::Target(starts, widths, 4, d, 0.85f, s.level), 0b1111, dt, 1.0f / 0.6f, f == 0);
            first = f ? first : s.level;
            still = still && s.level == first;
        }
        CHECK(still && first > 0.0f && first < 1.0f);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    Orbit();
    Bands();
    Steps();
    Pairs();
    Walk();
    std::printf("%d failure(s)\n", g_failures);
    return g_failures ? 1 : 0;
}
