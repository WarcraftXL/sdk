// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.scene.occlusion service: which world boxes are surely hidden behind the occluders an extension drew, from the
// depth of an earlier frame moved into the current camera, with no wait on the GPU. The wxl-modern-scene extension
// publishes it; the table grows by appending members, so a consumer reads a member only when structSize covers it. Every
// function is __cdecl and is called on the render thread, inside the world pass (between OnWorldRender and
// OnWorldRenderEnd).
//
// The cycle of a frame:
//   1. BeginFrame(view, projection): the current camera; the occlusion of this frame is built from the newest snapshot
//      the GPU has handed back (the first call of a frame builds it, later ones with the same camera do nothing).
//   2. TestBox(min, max, channel, key): 1 when the box is surely hidden, 0 when it may be seen or nothing is known.
//   3. The scene takes the snapshot itself, once a frame, at the end of the client's map object groups pass
//      (CWorldScene::RenderMapObjDefGroups), when the depth holds the terrain and the map objects and nothing else, and
//      only while some consumer tested a box in the last frames. Its depth is taken for the frames to come; the hidden
//      boxes given a key that were tested before it in that frame are checked against it by occlusion queries, read back
//      frames later, and those found seen are handed back by TakeMissed.
//   4. Exclude(boxes, count): during that pass, before it ends, a consumer names the boxes of the map objects it draws that
//      may move (a transport) or are seen through: the snapshot of this frame leaves them out, so they occlude nothing.
//
// Matrices are 16 floats, row-major, in Direct3D's convention (a point is a row vector: p' = p * M). `view` takes the
// caller's world into view space (x right, y up, z into the screen); `projection` is a perspective projection with depth
// 0..1 and w = view z, as the client hands it to Direct3D 9.

#ifndef WXL_SCENE_OCCLUSION_API_H
#define WXL_SCENE_OCCLUSION_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_SCENE_OCCLUSION_API_NAME    "wxl.scene.occlusion"
#define WXL_SCENE_OCCLUSION_API_VERSION 1

/// Channels a consumer tests its boxes on: each keeps its own counters and its own missed keys.
#define WXL_OCCLUSION_CHANNELS 4u

/// The scene takes a snapshot each frame until this many world passes after the last box a consumer tested. A consumer that
/// names boxes (Exclude) only while a snapshot may be taken follows the same window.
#define WXL_OCCLUSION_DEMAND_FRAMES 8u

/// The most boxes Exclude keeps for one frame's snapshot. A frame with more has no snapshot: a box that is not named
/// would occlude, and the scene cannot tell which.
#define WXL_OCCLUSION_MAX_EXCLUDED 8192u

/// Why BeginFrame answered what it did (WXL_OcclusionStats.status).
#define WXL_OCCLUSION_STATUS_OFF         0u ///< switched off by the extension's setting
#define WXL_OCCLUSION_STATUS_NO_SCENE    1u ///< no readable depth (see wxl.scene's status)
#define WXL_OCCLUSION_STATUS_NO_CAMERA   2u ///< the matrices are not a perspective camera
#define WXL_OCCLUSION_STATUS_WAITING     3u ///< no snapshot handed back yet
#define WXL_OCCLUSION_STATUS_STALE       4u ///< the newest snapshot is too old, or the camera jumped since
#define WXL_OCCLUSION_STATUS_READY       5u ///< boxes can be tested
#define WXL_OCCLUSION_STATUS_UNSUPPORTED 6u ///< the device lacks a format, a query or the programs

typedef struct WXL_OcclusionChannelStats
{
    uint32_t tested;   ///< boxes tested (since the start: a consumer takes the difference between two readings)
    uint32_t hidden;   ///< of them, answered hidden (since the start)
    uint32_t verified; ///< hidden boxes whose occlusion query came back (since the start)
    uint32_t missed;   ///< of those, found with pixels drawn: a box called hidden that was seen (since the start)
} WXL_OcclusionChannelStats;

typedef struct WXL_OcclusionStats
{
    uint32_t structSize;        ///< in: sizeof(WXL_OcclusionStats) of the caller; out: the size written
    uint32_t status;            ///< WXL_OCCLUSION_STATUS_*
    uint32_t frame;             ///< the world pass (wxl.scene's frame counter)
    uint32_t snapshotAge;       ///< world passes between the snapshot in use and this one
    uint32_t width, height;     ///< the occlusion grid, in texels
    uint32_t occludingTexels;   ///< texels that occlude something this frame
    uint32_t pendingReadbacks;  ///< snapshots the GPU has not handed back yet
    uint32_t pendingQueries;    ///< verification queries not read back yet
    uint32_t snapshotsTaken;    ///< since the start
    uint32_t snapshotsDropped;  ///< refused: the readback was not done, the device was lost, the copy failed
    float    buildMicroseconds;    ///< CPU time of this frame's build (the reprojection and the pyramid)
    float    captureMicroseconds;  ///< CPU time of the last snapshot taken (the pass, the copy order, the queries)
    float    readbackMicroseconds; ///< CPU time of the last copy read back (the lock and the conversion)
    WXL_OcclusionChannelStats channels[WXL_OCCLUSION_CHANNELS];
    /// GPU time of the timer slots since the start, in milliseconds, and how many frames it was read back for: a
    /// consumer divides the differences between two readings.
    float    gpuMilliseconds[4];
    uint32_t gpuReadings[4];
} WXL_OcclusionStats;

typedef struct WXL_SceneOcclusionApi
{
    uint32_t structSize; ///< members are only ever appended: check it before using a newer one
    uint32_t apiVersion;

    /// The camera of this world pass. @return 1 when boxes can be tested this frame.
    uint32_t(__cdecl* BeginFrame)(const float view[16], const float projection[16]);

    /// 1 when the box (world, as the camera's `view` takes it) is surely hidden; 0 otherwise, and always when the frame is
    /// not ready, the box reaches the near plane or is off the screen. channel < WXL_OCCLUSION_CHANNELS. A key other
    /// than 0 asks for the answer 1 to be checked later (TakeMissed).
    uint32_t(__cdecl* TestBox)(const float boxMin[3], const float boxMax[3], uint32_t channel, uint32_t key);

    /// Names `count` boxes (6 floats each: min, then max, in the world as TestBox takes them) that the snapshot of this frame
    /// leaves out: the map objects among the occluders that may move, or that are seen through, occlude nothing. Call it
    /// while the client's map object groups pass runs, before it ends, as often as needed: the boxes add up. They are
    /// forgotten once the snapshot is taken, and at the next world pass if none was. Ignored while the occlusion is off or
    /// the frame is not a world pass; more than WXL_OCCLUSION_MAX_EXCLUDED boxes in a frame: no snapshot that frame.
    void(__cdecl* Exclude)(const float* boxes, uint32_t count);

    /// The keys of boxes called hidden on `channel` that their query found seen, since the last call. @return how many
    /// were written (at most `capacity`); the rest wait for the next call.
    uint32_t(__cdecl* TakeMissed)(uint32_t channel, uint32_t* keys, uint32_t capacity);

    /// The counters (every one since the start, or of the current frame). `reserved` is 0. @return 1.
    uint32_t(__cdecl* GetStats)(WXL_OcclusionStats* out, uint32_t reserved);

    /// A box drawn over the world at its end (no depth test), in `argb`, this frame only: to see the answers in game.
    void(__cdecl* DebugBox)(const float boxMin[3], const float boxMax[3], uint32_t argb);

    /// GPU timestamps around a part of the frame: slot < 4. Read back frames later, averaged in GetStats.
    void(__cdecl* GpuTimerBegin)(uint32_t slot);
    void(__cdecl* GpuTimerEnd)(uint32_t slot);
} WXL_SceneOcclusionApi;

#ifdef __cplusplus
}
#endif

#endif // WXL_SCENE_OCCLUSION_API_H
