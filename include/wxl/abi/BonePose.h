// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.m2.bone-pose service: bone poses an animation extension gives to the model extension, which applies them as
// it builds a model's bone matrices. The animation extension publishes it; the wxl-modern-m2 extension looks it up
// and, when it is there, calls Pose once per model in each animation pass.
//
// WHERE THE CALL IS. A model's animation pass (the client's CM2Model::AnimateMT) walks the bones parent before child,
// taking each one's sequence times and building its matrix. The model extension calls Pose once, before that walk, and
// keeps the entries for it. A posed bone's matrix then comes out of the pose, and every bone below it follows through
// the hierarchy as it does for any animated bone.
//
// WHAT A POSE IS. Without a pose a bone's local transform comes from its tracks at the current time: L, the 3x3
// rotation and scale (the identity when the bone has no rotation or scale track), and t, the translation track's value
// (zero without a track). The bone's matrix is L turned about the bone's pivot, then moved by t, then multiplied by its
// parent's matrix. A pose entry gives a 3x3 matrix M and a translation d, in the bone's local space, row vectors
// (v' = v * M), the layout of the client's C44Matrix without its fourth column:
//   - replacing (the default): L is M and t is d; the tracks' values at that time are not used;
//   - WXL_BONE_POSE_ADDITIVE: L is the tracks' L then M (the pose is applied after the tracks') and t is the tracks' t
//     plus d.
// A posed bone is built as an animated bone whether or not its flags mark it so. The entries are for this pass only:
// the model extension asks again in the next, so a pose that eases in or out is the provider's to compute.
//
// THREADS. The client runs animation passes on its worker threads. Pose may be called from any of them, several at
// once: it must be thread-safe, quick (it is asked for every model in every pass, and answers 0 at once for a model it
// does not pose) and must not call into the client or wait for the main thread.

#ifndef WXL_BONE_POSE_API_H
#define WXL_BONE_POSE_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_BONE_POSE_API_NAME    "wxl.m2.bone-pose"
#define WXL_BONE_POSE_API_VERSION 1

// WXL_BonePoseEntry::flags
#define WXL_BONE_POSE_ADDITIVE 0x1u ///< the pose is applied after the tracks' value instead of replacing it

/// One posed bone. The caller allocates an array of these: the size is given in WXL_BonePoseRequest::entrySize.
typedef struct WXL_BonePoseEntry
{
    uint16_t bone;  ///< index in the model's bone array; at or past the model's bone count: ignored; the last entry of a bone wins
    uint16_t flags; ///< WXL_BONE_POSE_*
    float    m[9];  ///< M: the rows a, b, c of the 3x3 rotation and scale, three floats each
    float    d[3];  ///< d: the translation, in the model's units, added to the bone's pivot as a translation track is
} WXL_BonePoseEntry;

/// One call's input and output. The first member is the size of the structure the caller allocated.
typedef struct WXL_BonePoseRequest
{
    uint32_t structSize;        ///< in: sizeof(WXL_BonePoseRequest) of the caller
    uint32_t boneCount;         ///< in: the model's bones
    const void* model;          ///< in: the client's CM2Model, to tell the models apart; valid during the call only
    uint32_t time;              ///< in: the client's scene time in milliseconds
    uint32_t entrySize;         ///< in: sizeof(WXL_BonePoseEntry) of the caller; entries are written at this stride
    WXL_BonePoseEntry* entries; ///< out: room for `capacity` entries
    uint32_t capacity;          ///< in: how many entries `entries` has room for
    uint32_t count;             ///< out: the entries written, at most capacity; 0: the model is not posed
} WXL_BonePoseRequest;

typedef struct WXL_BonePoseApi
{
    uint32_t structSize; ///< members are only ever appended: check it before using a newer one
    uint32_t apiVersion;

    /// Fills `request->entries` with the poses of the model's bones for this pass. @return request->count (0 when the
    /// model is not posed, and when `request` is NULL).
    uint32_t(__cdecl* Pose)(WXL_BonePoseRequest* request);
} WXL_BonePoseApi;

#ifdef __cplusplus
}
#endif

#endif // WXL_BONE_POSE_API_H
