// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.gxnative service: a full-screen pass run by the renderer itself, by the name of its program, at the point of
// the frame where it is asked for. The wxl-host extension publishes it.
//
// Only a renderer that draws the game's GX stream itself offers it: with the client's Direct3D 9 renderer the service
// is there but Available() answers 0, and an extension keeps drawing its effect with IDirect3DDevice9.
//
// Every function is __cdecl and is called on the client's render thread (its main thread), from an event of the frame
// (OnWorldRenderEnd, OnLiquidRender, OnWorldSceneEnd...). A pass asked for between two draws runs between them: one
// asked for at OnWorldRenderEnd runs after the world and before the interface.
//
// The parameters are a block of bytes handed to the program as they are; the program and the caller agree on their
// layout. The inputs are textures the client made (CGxTex*); the scene's colour so far and the world's depth are asked
// for with flags. A name the renderer does not know, or a pass it cannot run, is skipped and said in its log: a pass
// never stops the game.
//
// Version 2 adds compute passes and volumes. A compute pass (WXL_GX_NATIVE_COMPUTE) runs the program
// "<name>.cs.spv" (entry CsMain) over rect[0] x rect[1] x rect[2] groups instead of a full-screen triangle. A volume
// (WXL_GX_NATIVE_INPUT_VOLUME) is memory the renderer keeps from one frame to the next for the pass's extension, named by
// a number and laid out as a 2D or 3D image of a format: a pass writes it through its address (WXL_GX_NATIVE_SAMPLER_
// STORAGE), a later pass samples it as a texture. The table's version tells which of these the renderer has:
// apiVersion >= 2.
//
// Version 3 adds what the passes know of the scene:
//   - the frame block: every pass reads, after its own parameter block (at params + paramBytes rounded up to 16), what
//     the renderer knows of the world this frame: its view and projection, its depth range (0..0.94 in the stock
//     client: CGWorldFrame::OnWorldRender's viewport, not the device's 0..1 after it) and viewport, the eye, the same
//     for the world of the frame before, a clock in double precision never wrapped, the frame's number and the window's
//     size. The renderer lays it out (its NativeFrame); GetScene gives the same to the CPU;
//   - WXL_GX_NATIVE_READS_LINEAR_DEPTH: the world's linear depth (yards) and its Hi-Z (min and max), made once a frame by
//     the renderer at the first pass that asks; WXL_GX_NATIVE_READS_HISTORY: the frame before's linear depth and colour
//     (kept from the first pass that asks on). Their slots are in the frame block;
//   - WXL_GX_NATIVE_INPUT_FILE: an image file (KTX2, or DDS; 2D or 3D, its mips) the renderer reads itself, once, by its
//     path in the client's data (the data chain first, then Extensions\<extension>\data\): `texture` is the path,
//     lower case, segments of a-z 0-9 . _ - split by '/'. A file that is missing or refused skips the pass, and the
//     renderer's log says why;
//   - WXL_GX_NATIVE_INPUT_SHARED_VOLUME: another extension's volume, `texture` its name "<extension>:<number>",
//     `reserved` the size the pass expects (WXL_GX_NATIVE_VOLUME_SIZE) or 0; by address (read and written) or sampled,
//     as its owner made it. A volume not made yet (or not of the size expected) is read as none (address 0, no slot):
//     the pass runs, the renderer's log says it once.
//
// Version 4 adds WXL_GX_NATIVE_READS_STENCIL and WXL_GX_NATIVE_READS_LIGHTS, and SetSceneLights, which uploads the
// shared point and spot lights the passes read.
//
// A table is only ever appended to: a consumer built against this header uses a version 2, 3 or 4 feature only when
// apiVersion is at least that version (and structSize covers the member).

#ifndef WXL_GX_NATIVE_API_H
#define WXL_GX_NATIVE_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_GX_NATIVE_API_NAME    "wxl.gxnative"
#define WXL_GX_NATIVE_API_VERSION 4
// The oldest table a consumer of this header can use: version 1's passes work with it.
#define WXL_GX_NATIVE_API_MIN_VERSION 1

#define WXL_GX_NATIVE_MAX_PARAM_BYTES 4096u ///< a multiple of 4
#define WXL_GX_NATIVE_MAX_INPUTS      8u
#define WXL_GX_NATIVE_MAX_NAME_BYTES  127u  ///< segments of a-z 0-9 . _ - split by '/': "<extension>/<program>"

// WXL_GxNativePass::flags
#define WXL_GX_NATIVE_READS_SCENE 0x1u ///< the program reads the scene's colour so far (a copy made before the pass)
#define WXL_GX_NATIVE_READS_DEPTH 0x2u ///< the program reads the world's depth
#define WXL_GX_NATIVE_BLEND       0x4u ///< the output is blended over the target with its alpha; else it replaces it
// Version 2: a compute pass. The program is "<name>.cs.spv" (CsMain), dispatched rect[0] x rect[1] x rect[2] groups
// (rect[3] 0, each count 1 to 65535); no target, no READS_SCENE, no BLEND; READS_DEPTH gives the window's depth. What
// it writes into its volumes is seen by every pass after it.
#define WXL_GX_NATIVE_COMPUTE     0x8u
// Version 3: the world's linear depth and its Hi-Z (their slots in the frame block).
#define WXL_GX_NATIVE_READS_LINEAR_DEPTH 0x10u
// Version 3: the frame before's linear depth and colour (their slots in the frame block, from the frame after the first
// pass that asks).
#define WXL_GX_NATIVE_READS_HISTORY      0x20u
// Version 4: the host snapshots and exposes the 8-bit semantic stencil buffer in the y component of the frame block's slots.
#define WXL_GX_NATIVE_READS_STENCIL      0x40u
// Version 4: the pass reads the shared per-frame point and spot lights buffer (the frame block's lights).
#define WXL_GX_NATIVE_READS_LIGHTS       0x80u

// WXL_GxNativeInput::kind
#define WXL_GX_NATIVE_INPUT_GX_TEXTURE 1u ///< texture: a CGxTex* the client made
#define WXL_GX_NATIVE_INPUT_FILE       2u ///< version 3: an image file the renderer reads itself; texture: its path
// Version 2: a volume the renderer keeps between frames for the pass's extension (the name's first segment).
// `texture` is WXL_GX_NATIVE_VOLUME(number, format), `reserved` WXL_GX_NATIVE_VOLUME_SIZE(width, height, depth). It is
// made, filled with zeros, the first time a pass names it, and made again (zeros again) when its format or size
// changes; it lives until the renderer stops. Its texels lie one after the other, x first, then y, then z, each of the
// format's size, as the program writes them through its address.
#define WXL_GX_NATIVE_INPUT_VOLUME     3u
// Version 3: another extension's volume; texture: its name "<extension>:<number>", reserved: the size expected or 0.
#define WXL_GX_NATIVE_INPUT_SHARED_VOLUME 4u
// Version 3: the longest path or shared volume's name.
#define WXL_GX_NATIVE_MAX_STRING_BYTES 127u

// WXL_GxNativeInput::sampler
#define WXL_GX_NATIVE_SAMPLER_LINEAR_CLAMP 0u
#define WXL_GX_NATIVE_SAMPLER_POINT_CLAMP  1u
#define WXL_GX_NATIVE_SAMPLER_LINEAR_WRAP  2u
#define WXL_GX_NATIVE_SAMPLER_POINT_WRAP   3u
// Version 2, volumes of the first 6 inputs only: the volume's memory by its address (read and written), not sampled.
#define WXL_GX_NATIVE_SAMPLER_STORAGE      4u

// Version 2: a volume's formats (the size of a texel).
#define WXL_GX_NATIVE_VOLUME_RGBA16F 1u ///< 8 bytes: four halves
#define WXL_GX_NATIVE_VOLUME_RG16F   2u ///< 4 bytes: two halves
#define WXL_GX_NATIVE_VOLUME_R32F    3u ///< 4 bytes
#define WXL_GX_NATIVE_VOLUME_RGBA8   4u ///< 4 bytes, unsigned normalized, r in the low byte
// A volume's name (1 to 255) and format, as WXL_GxNativeInput::texture.
#define WXL_GX_NATIVE_VOLUME(number, format) ((const void*)(uintptr_t)((((uint32_t)(format) & 0xFFu) << 8) | ((uint32_t)(number) & 0xFFu)))
// Its size, as WXL_GxNativeInput::reserved: width and height 1 to 2047, depth 1 to 1023 (1: a 2D image).
#define WXL_GX_NATIVE_VOLUME_SIZE(width, height, depth) \
    ((((uint32_t)(depth) & 0x3FFu) << 22) | (((uint32_t)(height) & 0x7FFu) << 11) | ((uint32_t)(width) & 0x7FFu))

// What Pass returns.
#define WXL_GX_NATIVE_OK           0u ///< written into the frame at this point
#define WXL_GX_NATIVE_UNAVAILABLE  1u ///< Available() is 0
#define WXL_GX_NATIVE_WRONG_THREAD 2u ///< not the render thread
#define WXL_GX_NATIVE_NOT_IN_FRAME 3u ///< outside a frame (before the scene's begin or after its present)
#define WXL_GX_NATIVE_INVALID      4u ///< the pass breaks a rule above: LastError() says which

/// One input of a pass. The caller allocates an array of these: the structure's size is fixed.
typedef struct WXL_GxNativeInput
{
    uint32_t    kind;     ///< WXL_GX_NATIVE_INPUT_*
    uint32_t    sampler;  ///< WXL_GX_NATIVE_SAMPLER_*
    /// The CGxTex* (kind GX_TEXTURE); WXL_GX_NATIVE_VOLUME(...) (kind VOLUME); a const char* path (kind FILE) or name
    /// (kind SHARED_VOLUME), zero-terminated.
    const void* texture;
    uint32_t    reserved; ///< 0; WXL_GX_NATIVE_VOLUME_SIZE(...) (kind VOLUME, and SHARED_VOLUME or 0)
} WXL_GxNativeInput;

/// One pass. The first member is the size of the structure the caller filled: members are only ever appended.
typedef struct WXL_GxNativePass
{
    uint32_t                 structSize; ///< sizeof(WXL_GxNativePass) of the caller
    uint32_t                 flags;      ///< WXL_GX_NATIVE_READS_SCENE | ...
    const char*              name;       ///< the program, zero-terminated, under the extension's name: "wxl-modern-adt/grade"
    const void*              params;     ///< paramBytes bytes, copied at the call
    uint32_t                 paramBytes; ///< 0 to WXL_GX_NATIVE_MAX_PARAM_BYTES, a multiple of 4
    uint32_t                 inputCount; ///< 0 to WXL_GX_NATIVE_MAX_INPUTS
    const WXL_GxNativeInput* inputs;
    int32_t                  rect[4];    ///< x0, y0, x1, y1 in pixels of the target; all 0: the whole target
    const void*              target;     ///< a CGxTex* render target, NULL: the back buffer
} WXL_GxNativePass;

/// What is known about the current frame. The first member is the size of the structure the caller allocated.
typedef struct WXL_GxNativeFrame
{
    uint32_t structSize; ///< in: sizeof(WXL_GxNativeFrame) of the caller; out: the size written
    uint32_t available;  ///< Available()
    uint32_t inFrame;    ///< 1 between the scene's begin and its present: Pass can be called
    uint32_t width;      ///< the back buffer, in pixels
    uint32_t height;
    uint32_t frame;      ///< the frames presented since the renderer started
    uint32_t passes;     ///< the passes written in the current frame so far
    uint32_t abi;        ///< the layout the renderer reads the passes in (changes with an incompatible renderer)
} WXL_GxNativeFrame;

/// Version 3: what the frame block says of the world, for the CPU (GetScene). The first member is the size of the
/// structure the caller allocated.
typedef struct WXL_GxNativeScene
{
    uint32_t structSize;     ///< in: sizeof(WXL_GxNativeScene) of the caller; out: the size written
    uint32_t world;          ///< 1 when this frame's world has begun (the members below are its); 0: the last world's, or zeros
    uint32_t clientFrame;    ///< the client's frame count at the world's begin
    uint32_t worldsBegun;    ///< since the renderer started
    double   seconds;        ///< the clock at the world's begin, never wrapped
    float    deltaSeconds;   ///< since the world before's begin
    float    nearPlane;      ///< yards
    float    view[16];       ///< row-major, row vectors: p_view = p_world * view
    float    projection[16]; ///< what the world is drawn with (Direct3D's z: 0 near, 1 far)
    float    viewport[6];    ///< the world's GX viewport: x_l, x_h, y_l, y_h (0..1, y from the bottom), z_l, z_h (its depth range)
    float    camera[3];      ///< the eye in the world, yards
    float    reserved0;
    uint32_t width;          ///< the back buffer, in pixels
    uint32_t height;
} WXL_GxNativeScene;

/// Version 4: one shared GPU point or spot light (48 bytes). The caller allocates an array of these: the structure's
/// size is fixed.
typedef struct WXL_GxNativeLight
{
    float    position[3]; ///< world-space position (yards)
    float    radius;      ///< influence radius (yards; <= 0 disables)
    float    color[3];    ///< linear RGB color
    float    intensity;   ///< luminous intensity multiplier
    uint32_t flags;       ///< light type and behavior flags
    uint32_t pad[3];      ///< reserved, spot cone parameters
} WXL_GxNativeLight;

typedef struct WXL_GxNativeApi
{
    uint32_t structSize; ///< members are only ever appended: check it before using a newer one
    uint32_t apiVersion;

    /// 1 when Pass can run a pass in this session: the renderer draws the GX stream itself and the passes are on.
    uint32_t(__cdecl* Available)(void);

    /// Writes the pass into the frame at this point: WXL_GX_NATIVE_OK, or why not (nothing is written then).
    uint32_t(__cdecl* Pass)(const WXL_GxNativePass* pass);

    /// Fills `out` (up to the caller's structSize) with the state of the current frame. Returns out->available.
    uint32_t(__cdecl* GetFrame)(WXL_GxNativeFrame* out);

    /// Why the last Pass that did not return WXL_GX_NATIVE_OK refused, on this thread; "" when none did.
    const char*(__cdecl* LastError)(void);

    /// Version 3: fills `out` (up to the caller's structSize) with the world's frame block. Returns out->world.
    uint32_t(__cdecl* GetScene)(WXL_GxNativeScene* out);

    /// Version 4: uploads the shared per-frame point and spot light list (up to 2048 lights) for native passes.
    uint32_t(__cdecl* SetSceneLights)(const WXL_GxNativeLight* lights, uint32_t count);
} WXL_GxNativeApi;

#ifdef __cplusplus
}
#endif

#endif // WXL_GX_NATIVE_API_H
