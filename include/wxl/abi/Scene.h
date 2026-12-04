// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.scene service: the world's depth and normals, readable as textures, every frame. The wxl-modern-scene extension
// publishes it; the table grows by appending members, so a consumer reads a member only when structSize covers it. Every
// function is __cdecl and is called on the render thread, from an event of the frame (OnLiquidRender, OnWorldSceneEnd,
// OnWorldRenderEnd), except SetHorizonBudget and GetHorizonBudget, which any thread may call at any time.

#ifndef WXL_SCENE_API_H
#define WXL_SCENE_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_SCENE_API_NAME    "wxl.scene"
#define WXL_SCENE_API_VERSION 1

/// The map object groups the client's own horizon draw holds in one frame: what GetHorizonBudget answers until an
/// extension that draws the horizon list itself says otherwise (SetHorizonBudget).
#define WXL_SCENE_HORIZON_CLIENT_GROUPS 256u

/// How far the current frame's world has been drawn into the depth texture.
#define WXL_SCENE_STAGE_NONE     0u ///< the world pass has not started: the texture is last frame's, or empty
#define WXL_SCENE_STAGE_STARTED  1u ///< the pass started and the buffer is cleared; the opaque world is being drawn
#define WXL_SCENE_STAGE_OPAQUE   2u ///< terrain, map objects and opaque models are drawn; the liquid pass is about to draw
#define WXL_SCENE_STAGE_COMPLETE 3u ///< the whole world is drawn, transparent things and liquids included

/// Why the scene is or is not available (WXL_SceneFrame.status).
#define WXL_SCENE_STATUS_OFF          0u ///< switched off by the extension's setting
#define WXL_SCENE_STATUS_WAITING      1u ///< no world pass seen yet, or none since the device was reset
#define WXL_SCENE_STATUS_READY        2u ///< depth (and normals) are made for the current size
#define WXL_SCENE_STATUS_LOST         3u ///< the device is lost
#define WXL_SCENE_STATUS_NO_INTZ      4u ///< the device cannot make a readable depth surface (INTZ)
#define WXL_SCENE_STATUS_MULTISAMPLED 5u ///< the client draws with multisampling (gxMultisample > 1): a readable depth cannot match
#define WXL_SCENE_STATUS_FAILED       6u ///< creating the targets failed for this size, or the extension's programs did not compile

/// What is known about the current frame. The first member is the size of the structure the caller allocated.
typedef struct WXL_SceneFrame
{
    uint32_t structSize;   ///< in: sizeof(WXL_SceneFrame) of the caller; out: the size written
    uint32_t status;       ///< WXL_SCENE_STATUS_*
    uint32_t valid;        ///< 1 when GetDepthTexture answers and the projection below is the world's
    uint32_t stage;        ///< WXL_SCENE_STAGE_*
    uint32_t frame;        ///< counts the world passes drawn since the game started; 0 before the first
    uint32_t generation;   ///< counts how many times the textures were made again: a cache of a texture compares it
    uint32_t width;        ///< the depth texture, in pixels
    uint32_t height;
    uint32_t normalWidth;  ///< the normal texture; 0 when normals are off
    uint32_t normalHeight;
    uint32_t normalsReady; ///< 1 when this frame's normals are made (GetNormalTexture makes them when they are not)
    uint32_t reserved;

    /// The projection of the world pass. With d = (raw - zMin) / (zMax - zMin) and raw what the depth texture holds:
    ///   viewZ = projA / (d - projB)               (yards along the view axis)
    ///   viewX = (u * 2 - 1) * viewZ / xScale       (u, v: 0..1 across the viewport, v down)
    ///   viewY = (1 - v * 2) * viewZ / yScale
    /// View space is Direct3D's: x right, y up, z into the screen.
    float xScale;
    float yScale;
    float projA;
    float projB;
    float zMin;
    float zMax;
    float nearZ;
    float farZ;
    /// The part of the texture the world is drawn into, as fractions of its size: u0, v0, u1, v1 (v down). 0, 0, 1, 1
    /// except while the world is letterboxed.
    float viewport[4];
} WXL_SceneFrame;

typedef struct WXL_SceneApi
{
    uint32_t structSize; ///< members are only ever appended: check it before using a newer one
    uint32_t apiVersion;

    /// Fills `out` (up to the caller's structSize) with the state of the current frame. @return out->valid.
    uint32_t(__cdecl* GetFrame)(WXL_SceneFrame* out);

    /// The world's depth as an IDirect3DTexture9* in INTZ format (FOURCC 'INTZ'), or NULL when GetFrame says it is not
    /// valid. Not AddRef'd: it lives until the device is lost (OnDeviceLost) or the size changes (generation changes),
    /// and the next frame's world pass clears it. Sample it with point filtering: .r is the raw depth-buffer value.
    /// While the world pass runs, the texture is also the bound depth buffer: sample it with depth writes off.
    void*(__cdecl* GetDepthTexture)(void);

    /// The view-space normals as an IDirect3DTexture9*: rgb = normal / 2 + 1/2 (unit vectors facing the camera, so z is
    /// below 1/2), a = 1 where there is geometry and 0 for the sky. Made from the depth at the moment of the first call
    /// of the frame (or of the first liquid pass, when the extension's Normals setting is on), so a call from
    /// OnLiquidRender gets the normals of the opaque world. NULL when unavailable. The size is normalWidth x normalHeight.
    void*(__cdecl* GetNormalTexture)(void);

    /// Makes this frame's normals now if they are not made yet. @return 1 when the normal texture can be read.
    uint32_t(__cdecl* CaptureNormals)(void);

    /// A raw depth value as yards along the view axis; the far plane for the sky, 0 when the frame is not valid.
    float(__cdecl* LinearizeDepth)(float raw);

    /// The view-space position of the pixel at (u, v) (0..1, v down) holding the raw depth value, written to out[3].
    /// @return 0 when the frame is not valid (out is zeroed).
    uint32_t(__cdecl* ViewPosition)(float u, float v, float raw, float out[3]);

    /// The extension that draws the client's horizon list (CWorldScene::RenderHorizon) itself says how many map object
    /// groups that draw holds in one frame, summed over the map objects of the list (each counted by its root's group
    /// count); 0: no bound. It calls this when it installs its draw. The last call wins; the value is kept until the
    /// game ends.
    void(__cdecl* SetHorizonBudget)(uint32_t maxGroups);

    /// The groups the horizon draw holds in one frame, for a producer of the horizon list that must not list more:
    /// WXL_SCENE_HORIZON_CLIENT_GROUPS until SetHorizonBudget is called; 0: no bound.
    uint32_t(__cdecl* GetHorizonBudget)(void);
} WXL_SceneApi;

#ifdef __cplusplus
}
#endif

#endif // WXL_SCENE_API_H
