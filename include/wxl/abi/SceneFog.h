// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.scene.fog service: the world's fog state of the current frame, for the extensions that hide a change in it (a
// model's or a map object's level of detail) or fog their own draws by it. The wxl-modern-scene extension publishes it;
// the table grows by appending members, so a consumer reads a member only when structSize covers it. The state is
// computed at the start of each world frame (OnWorldRender, at the first priority: before an OnWorldRender handler of
// another extension reads it), from the lighting and the camera, and does not depend on anything being drawn. It is read, from the thread that runs the world frame, by a copy.

#ifndef WXL_SCENE_FOG_API_H
#define WXL_SCENE_FOG_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_SCENE_FOG_API_NAME    "wxl.scene.fog"
#define WXL_SCENE_FOG_API_VERSION 1

/// The fog state. The first member is the size of the structure the caller allocated. When a member says it is valid
/// only under a condition, it holds 0 otherwise.
typedef struct WXL_SceneFogState
{
    uint32_t structSize; ///< in: sizeof(WXL_SceneFogState) of the caller; out: the size written
    /// 1 when the retail fog is the world's fog this frame: the world is lit by a retail light set, no scripted fog is
    /// on and the camera is not under a liquid. 0 otherwise (the client's own fog is the world's); the members that say
    /// "when active" are then 0. structSize, active and frame are always valid.
    uint32_t active;
    uint32_t frame;      ///< the world frame this state was computed for; counts every world frame since the game started
    uint32_t paramsId;   ///< when active: the LightParams set the fog was made from

    /// When active: yards along the ground, at the camera's height, past which less than 5% of the scene is left; at
    /// most farClip.
    float opaqueDistance;
    /// When active and opaqueDistance > 0: ln(20) / opaqueDistance, so the share left at d yards is about exp(-density * d).
    float density;
    /// The client's far clip as its day and night code holds it, in yards; 0 when it holds nothing sensible.
    float farClip;

    /// The distance the world is drawn to (World::s_farClip), in yards, after the extension brought it to its
    /// RetailViewDistance setting; 0 when it holds nothing sensible. viewFogStart and viewFogEnd are valid when it is
    /// above 0, whether or not the fog is active.
    float viewDistance;
    /// Where the view's end fog starts, in yards: viewDistance times the RetailViewFogStart setting; viewDistance when
    /// the RetailViewFog setting is off.
    float viewFogStart;
    /// Where the view's end fog is opaque, in yards: viewDistance; 0 when the RetailViewFog setting is off (no ramp).
    float viewFogEnd;

    /// 1 when colour is this frame's: the fog is active and a sane ramp was made from it.
    uint32_t colourValid;
    /// When colourValid: the retail fog's colour (linear 0..1, r g b) at the opaque distance along the ground, the colour
    /// that draws writing no depth are fogged toward.
    float colour[3];
    /// 1 when rampRow is this frame's: the fog is active and its density is above 0 and at most 0.3 (an opaque distance
    /// of about 10 yards or more).
    uint32_t rampValid;
    /// When rampValid: the row of the client's fog ramp that stands for the retail fog: (-density / order, 1, order, 0)
    /// with order 64. The share of the scene left at view depth z is min(pow(max(row[1] + z * row[0], 0), row[2]), 1),
    /// which tends to exp(-density * z) as the order grows and is within 20% of it at 5 e-folds.
    float rampRow[4];

    /// 1 when record, ambient, direct and lightHeld are this frame's: a light state at the camera (wxl.light's, or the last
    /// one of the map held) made a record whose every register is a number. Unlike the members that say "when active", it
    /// does not wait for the fog to be the world's: under a scripted fog, under a liquid or on a map lit by a set the retail
    /// tables do not hold, a light state at the camera still makes it (the fog volumes of the liquids are fogged by it).
    uint32_t recordValid;
    /// When recordValid: the retail height fog as the retail pixel programs read one fog record, f[k] = record[k] (14 rows of
    /// 4 floats), made from the light state at the camera with the fog style at the camera applied, the camera's height, the
    /// way toward the sun (record[8] xyz), the view's end fog (record[7] yz, record[1] yzw) and the far clip; weight 1.
    float record[14][4];
    /// When recordValid: 1 when the light state is the one held (wxl.light had none at the camera).
    uint32_t lightHeld;
    /// When recordValid: the ambient and the direct colour (linear 0..1, r g b) of the light state the record was made from.
    float ambient[3];
    float direct[3];

    /// 1 when toView and toWorld are this frame's: the world's camera is set and its view can be inverted.
    uint32_t viewValid;
    /// When viewValid: the world's view, as the rows the client's view matrix holds for the world pass (row vectors:
    /// view = rel.x toView[0] + rel.y toView[1] + rel.z toView[2], rel the point minus the camera in world axes; the fourth
    /// column 0), and toWorld its inverse (view space back to world axes, the same layout).
    float toView[3][4];
    float toWorld[3][4];

    /// 1 when the distance the world is drawn to (viewDistance) was brought under the client's own far clip this frame by the
    /// RetailViewDistance setting on a retail map; 0 otherwise.
    uint32_t viewCut;
    /// The client's own far clip (its farclip variable, as the map's load or the variable last set it), in yards; 0 when it
    /// holds nothing sensible.
    float clientFarClip;
} WXL_SceneFogState;

typedef struct WXL_SceneFogApi
{
    uint32_t structSize; ///< members are only ever appended: check it before using a newer one
    uint32_t apiVersion;

    /// Copies the state of the current frame into `out`, up to the caller's structSize (structSize is set to the size
    /// written). @return out->active, 0 when `out` is NULL.
    uint32_t(__cdecl* GetState)(WXL_SceneFogState* out);
} WXL_SceneFogApi;

#ifdef __cplusplus
}
#endif

#endif // WXL_SCENE_FOG_API_H
