// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.maplight service: the hand-placed point and spot lights of a retail map (the map's light file), as the vertex
// programs of terrain, map objects and models read them, and as the fog and the water see them. The wxl-modern-scene
// extension publishes it; the table grows by appending members, so a consumer reads a member only when structSize
// covers it. Every function is __cdecl and is called on the render thread. The pointers a call is given are read or
// written during the call only.
//
// A light as the programs read it is four rows of four floats (WXL_MapLightRows). With l the vector from a vertex to the
// light (both less the same origin) and d its length:
//     light += colour * saturate(dot(normalize(l), n)) * window * cone / (c + l1 * d + q * d * d)
//     window = 1 - smoothstep(x),  x = saturate(d * endWindow - 3)     (0 at attenuationEnd, 1 within its 3/4)
//     cone   = 1 for a point (direction zero), else smoothstep(cosOuter, cosInner, dot(-normalize(l), direction))
// and the vertex's light is held under 1 a channel, as the client holds the light of its own point lights.
//
// The colours in a row are the colours of the frame: the file's colour times its intensity, the colour scale
// (ColourScale) and, when the extension's flicker is on, the light's animation. Rows kept from an earlier call hold the
// colours of that call: while ColourStamp stays, they are the colours a new call would write.

#ifndef WXL_MAP_LIGHT_API_H
#define WXL_MAP_LIGHT_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_MAP_LIGHT_API_NAME    "wxl.maplight"
#define WXL_MAP_LIGHT_API_VERSION 1

/// The lights SharedLights offers: those within this many yards of the camera, at most this many.
#define WXL_MAP_LIGHT_SHARED_RANGE 220.0f
#define WXL_MAP_LIGHT_SHARED_MAX   128u

/// WXL_MapLightLamp.flags
#define WXL_MAP_LIGHT_LAMP_SPOT 0x1u ///< a spot light: its direction and cosines are set

/// One light for a vertex program: four rows of four floats.
typedef struct WXL_MapLightRows
{
    float position[3];  ///< the light's position less the origin the call was given (game coordinates: x north, y west, z up)
    float endWindow;    ///< 4 / attenuationEnd: the window's rate (0: no window)
    float colour[3];    ///< the frame's colour, see above
    float cosInner;     ///< a spot's cosine of its inner angle (full light within); 0 for a point
    float constant;     ///< the client's terms: 1 / (c + l d + q d^2), 1 at attenuationStart, 1/16 at attenuationEnd
    float linear;
    float quadratic;
    float reserved;     ///< 0
    float direction[3]; ///< a spot's unit direction (where it shines); 0 0 0 for a point
    float cosOuter;     ///< a spot's cosine of its outer angle (no light past); 0 for a point
} WXL_MapLightRows;

/// One light of the map as the file gives it, in world coordinates, for a consumer that sums or tests lights itself (a
/// grid of the fog's, say). Nothing in it follows the frame: multiply colour by ColourScale.
typedef struct WXL_MapLightLamp
{
    float    position[3];   ///< game coordinates
    float    end;           ///< attenuationEnd, yards: no light past it
    float    colour[3];     ///< the file's colour (0..1) times its intensity; no colour scale, no flicker
    float    start;         ///< attenuationStart, yards
    float    constant;      ///< the client's terms for start and end, as in WXL_MapLightRows
    float    linear;
    float    quadratic;
    uint32_t flags;         ///< WXL_MAP_LIGHT_LAMP_*
    float    direction[3];  ///< a spot's unit direction; zero for a point
    float    cosInner;      ///< a spot's cosine of its inner angle; 0 for a point
    float    cosOuter;      ///< a spot's cosine of its outer angle; 0 for a point
    uint32_t id;            ///< the file's light id
    uint32_t reserved[2];   ///< 0
} WXL_MapLightLamp;

typedef struct WXL_MapLightApi
{
    uint32_t structSize; ///< members are only ever appended: check it before using a newer one
    uint32_t apiVersion;

    /// The lights whose reach (attenuationEnd) touches the world box (box[0..2] its least corner, box[3..5] its greatest):
    /// up to `max` written to `out`, positions less `camera`; returns the count written, `reached` (when not null) the
    /// count reaching. When more reach the box than `max`, the `max` giving it the most are written, the best first;
    /// otherwise they are not ranked, in an order that depends on the lights and the box only (the same for the same
    /// box and lights). 0 without map lights (no file, a place outside the world's lights).
    uint32_t(__cdecl* LightsInBox)(const float box[6], const float camera[3], WXL_MapLightRows* out, uint32_t max, uint32_t* reached);

    /// What the colours are multiplied by now (1 in full day); 0 while the map has no lights.
    float(__cdecl* ColourScale)(void);

    /// Changes whenever the map's lights are made again (another map, the map left): cached answers are stale.
    uint32_t(__cdecl* Generation)(void);

    /// Changes with each frame whose colours differ from the frame before's (the scale, other lights, every frame
    /// while lights flicker). Rows kept from an earlier call hold the colours of that call: while this stays, they are
    /// still the colours a new call would write; Generation does not tell it.
    uint32_t(__cdecl* ColourStamp)(void);

    /// How many lights the map has once made: 0 when it has none.
    uint32_t(__cdecl* LightCount)(void);

    /// The same answer as LightsInBox, for the ground box of a terrain chunk (the least and greatest of its heights, the
    /// chunk's square on x and y): the answer for a box is kept from one frame to the next while the lights stay and is
    /// the one worked out again, so a vertex on the edge of two chunks is lit alike from both. The lights are not ranked,
    /// and come in the order of LightsInBox, when no more than `max` reach the box. Asking it also tells the extension that
    /// the terrain is lit by these lights and not by the client's own choice (the MapLightTerrainSkipChoice setting).
    uint32_t(__cdecl* LightsInChunk)(const float box[6], const float camera[3], WXL_MapLightRows* out, uint32_t max, uint32_t* reached);

    /// The lights nearest to `centre` whose reach touches the cube of half side `radius` around it, the nearest first,
    /// up to `max` written, positions less `origin`; lights whose colour is black this frame are left out. `reached`
    /// (when not null) is the count touching the cube.
    uint32_t(__cdecl* LightsNear)(const float centre[3], float radius, const float origin[3], WXL_MapLightRows* out, uint32_t max, uint32_t* reached);

    /// The lights the frame's passes share: those nearest the world camera within WXL_MAP_LIGHT_SHARED_RANGE yards, the
    /// nearest first, up to min(max, WXL_MAP_LIGHT_SHARED_MAX) written, positions in world coordinates (origin 0). The set
    /// is made once for each world frame: every call of a frame gets the same lights. `frame` (when not null) receives the
    /// number of the world frame it was made for, so a consumer that uploads the set uploads it once a frame.
    uint32_t(__cdecl* SharedLights)(WXL_MapLightRows* out, uint32_t max, uint32_t* frame);

    /// The lights of the map whose reach touches the world box, as the file gives them, in the map's order (the same
    /// order for the same box, so sums made over them are the same): up to `max` written (`out` may be NULL, to count);
    /// `reached` (when not null) the count touching the box. Spot lights are included, flagged.
    uint32_t(__cdecl* Lamps)(const float box[6], WXL_MapLightLamp* out, uint32_t max, uint32_t* reached);
} WXL_MapLightApi;

#ifdef __cplusplus
}
#endif

#endif // WXL_MAP_LIGHT_API_H
