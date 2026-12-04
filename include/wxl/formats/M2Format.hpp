// SPDX-License-Identifier: GPL-3.0-or-later
// The model file (.m2): the MD20 records the client's loader reads, the chunks of a chunked model (MD21), the arrays
// of its header by version, and what newer versions (272 to 274) change. The other files of a model (.skin, .anim,
// .bone, .skel, .phys) are in M2Files.hpp and M2Phys.hpp.

#pragma once

#include "wxl/formats/Chunks.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>

/// What a model's files hold, as stored. A chunk's data is little endian; the tags of every file but .phys are stored
/// as read (Tag("MD21", TagOrder::AsRead)). Nothing here says what a reader does with a chunk.
namespace wxl::formats::m2
{
    constexpr uint32_t kMagicMD20 = 0x3032444D; // 'MD20', the only magic the loader accepts

    constexpr uint32_t kClientVersion = 264;    // the header version the loader reads

    constexpr uint32_t kFlagUseTextureCombinerCombos = 0x8; // global_flags: header carries that trailing array

#pragma pack(push, 1)

    /// A count and an offset into the model buffer (a pointer once parsed).
    struct M2Array { uint32_t count; uint32_t offset; };

    /// The MD20 header: the exact on-disk layout the loader reads.
    struct M2Header
    {
        uint32_t magic;                  // 0x00
        uint32_t version;                // 0x04
        M2Array  name;                   // 0x08
        uint32_t globalFlags;            // 0x10
        M2Array  globalLoops;            // 0x14
        M2Array  sequences;              // 0x1C
        M2Array  sequenceLookup;         // 0x24
        M2Array  bones;                  // 0x2C
        M2Array  boneLookup;             // 0x34
        M2Array  vertices;               // 0x3C
        uint32_t numSkinProfiles;        // 0x44
        M2Array  colors;                 // 0x48
        M2Array  textures;               // 0x50
        M2Array  textureWeights;         // 0x58
        M2Array  textureTransforms;      // 0x60
        M2Array  textureReplacements;    // 0x68
        M2Array  materials;              // 0x70
        M2Array  boneCombos;             // 0x78
        M2Array  textureCombos;          // 0x80
        M2Array  textureUnitLookup;      // 0x88
        M2Array  textureWeightCombos;    // 0x90
        M2Array  textureTransformCombos; // 0x98
        float    boundingBox[6];         // 0xA0
        float    boundingSphereRadius;   // 0xB8
        float    collisionBox[6];        // 0xBC
        float    collisionSphereRadius;  // 0xD4
        M2Array  collisionIndices;       // 0xD8
        M2Array  collisionPositions;     // 0xE0
        M2Array  collisionNormals;       // 0xE8
        M2Array  attachments;            // 0xF0
        M2Array  attachmentLookup;       // 0xF8
        M2Array  events;                 // 0x100
        M2Array  lights;                 // 0x108
        M2Array  cameras;                // 0x110
        M2Array  cameraLookup;           // 0x118
        M2Array  ribbonEmitters;         // 0x120
        M2Array  particleEmitters;       // 0x128
        M2Array  textureCombinerCombos;  // 0x130  (only if globalFlags & kFlagUseTextureCombinerCombos)

        /// The header base as bytes.
        uint8_t*       base()       { return reinterpret_cast<uint8_t*>(this); }
        const uint8_t* base() const { return reinterpret_cast<const uint8_t*>(this); }
    };

    /// One animation sequence. flags 0x20: keys embedded (else streamed from a .anim file); 0x40: no keys of
    /// its own, aliasNext is the index of the next sequence of a ring sharing one key set.
    struct M2Sequence
    {
        uint16_t id;             // 0x00
        uint16_t variationIndex; // 0x02
        uint32_t duration;       // 0x04
        float    movespeed;      // 0x08
        uint32_t flags;          // 0x0C  bit 0x20 = embedded
        int16_t  frequency;      // 0x10
        uint16_t _pad12;         // 0x12
        uint32_t replayMin;      // 0x14
        uint32_t replayMax;      // 0x18
        uint32_t blendTime;      // 0x1C
        uint8_t  _bounds[0x1C];  // 0x20
        int16_t  variationNext;  // 0x3C  index of the next variation of this id, -1 = none
        uint16_t aliasNext;      // 0x3E  index of the next ring member (see flags bit 0x40)
    };

    // M2Texture type values.
    constexpr uint32_t kTexTypeHardcoded = 0;
    constexpr uint32_t kTexTypeObjectSkin = 2;
    constexpr uint32_t kTexTypeWeaponBlade = 3;
    // Hair and facial hair: the character code writes the handle at every texture of this type.
    constexpr uint32_t kTexTypeCharHair = 6;

    /// One skin submesh; character and component skins may use level as indexStart's high bits
    /// ((level << 16) | indexStart), others as a LOD marker.
    struct M2SkinSection
    {
        uint16_t skinSectionId;     // 0x00
        uint16_t level;             // 0x02
        uint16_t vertexStart;       // 0x04
        uint16_t vertexCount;       // 0x06
        uint16_t indexStart;        // 0x08
        uint16_t indexCount;        // 0x0A
        uint16_t boneCount;         // 0x0C
        uint16_t boneComboIndex;    // 0x0E
        uint16_t boneInfluences;    // 0x10
        uint16_t centerBoneIndex;   // 0x12
        float    centerPosition[3]; // 0x14
        float    sortCenterPos[3];  // 0x20
        float    sortRadius;        // 0x2C
    };

    constexpr uint32_t kBoneFlagTransformed = 0x200u; // M2CompBone flags: a non-identity local transform

#pragma pack(pop)

    static_assert(sizeof(M2Array) == 8, "M2Array");
    static_assert(offsetof(M2Header, vertices) == 0x3C, "vertices");
    static_assert(offsetof(M2Header, cameras) == 0x110, "cameras");
    static_assert(offsetof(M2Header, particleEmitters) == 0x128, "particleEmitters");
    static_assert(offsetof(M2Header, textureCombinerCombos) == 0x130, "textureCombinerCombos");
    static_assert(sizeof(M2Sequence) == 0x40, "M2Sequence");
    static_assert(offsetof(M2Sequence, blendTime) == 0x1C, "blendTime");
    static_assert(sizeof(M2SkinSection) == 0x30, "M2SkinSection");
    static_assert(offsetof(M2SkinSection, level) == 0x02, "M2SkinSection.level");

    // Newer files.

    /// The versions of a chunked model's MD20 block: the client reads 264 (kClientVersion), newer files are 272 to 274.
    inline constexpr uint32_t kFirstNewer = 272, kLastNewer = 274;

    /// The chunk tag that carries the MD20 block in a chunked model.
    inline constexpr uint32_t kTagMD21 = Tag("MD21", TagOrder::AsRead);

    /// The record sizes newer files change: a particle emitter is the client's 0x1DC record then 16 bytes, a camera
    /// is the client's 0x64 record with its field of view made a track at the end. The camera's tracks (positions,
    /// target, roll) lie at the same offsets in both; the client's field of view is a float at kCameraFovOffset.
    inline constexpr uint32_t kClientParticleSize = 0x1DC, kNewerParticleSize = 0x1EC;
    inline constexpr uint32_t kClientCameraSize = 0x64, kNewerCameraSize = 0x74;
    inline constexpr uint32_t kCameraTrackOffsets[] = {0x0C, 0x2C, 0x4C}; // positions, target, roll
    inline constexpr uint32_t kCameraFovOffset = 0x60; // client: a float; newer: an M2Track (kTrackSize bytes)

#pragma pack(push, 1)

    /// An animation track: its sizes are those of a texture weight, colour or transform record's tracks too.
    struct M2Track
    {
        uint16_t interpolation;  // 0x00
        int16_t  globalSequence; // 0x02
        M2Array  timestamps;     // 0x04  one array per sequence
        M2Array  values;         // 0x0C  one array per sequence
    };

#pragma pack(pop)

    inline constexpr uint32_t kTrackSize = 0x14;

    static_assert(sizeof(M2Track) == kTrackSize, "M2Track");

    /// The first version whose batches' geosetIndex field is their second flags: before it the field holds geoset
    /// numbers, so its bits say nothing there.
    inline constexpr uint32_t kFirstSecondFlags = 274;

    /// Second flags bit: the batch is a projected decal (ground decals, blood pools, caustics).
    inline constexpr uint32_t kBatchFlags2Projected = 0x2;

    /// A batch's shader field: in the client's files a number the client maps, with 0x8000 marking a layer merged
    /// into the batch before it; in newer files 0x8000 is set and the low 15 bits are the effect's number.
    inline constexpr uint32_t kBatchShaderEffectFlag = 0x8000, kBatchShaderEffectMask = 0x7FFF;

    /// M2CompBone flags bit: a physics rig drives the bone.
    inline constexpr uint32_t kBoneFlagPhysics = 0x400u;

    /// The files of a model.
    enum class FileKind : uint8_t
    {
        Model,   ///< .m2: MD20 (the client's) or MD21 (chunks around an MD20 block)
        Skin,    ///< <model>NN.skin: one skin profile
        LodSkin, ///< <model>_lodNN.skin: a distance skin profile
        Anim,    ///< .anim: a sequence's keys, raw (the client's) or chunked
        Skel,    ///< .skel: bones, sequences and attachments shared by models
        Bone,    ///< .bone: an alternative set of bone matrices
        Phys,    ///< .phys: rigid bodies, shapes and joints
        Count,
    };

    /// A chunk of the file, or an array of its header (MD20, SKIN), keyed by the array's offset in the header.
    enum class Scope : uint8_t
    {
        Chunk,
        Header,
    };

    /// The header count a chunk's records follow, when they follow one.
    enum class CountOf : uint8_t
    {
        None,
        Textures,
        Particles,
        Lights,
        MaterialsAndParticles,
        SkinProfilesAtLeast, ///< the skin profiles, then any distance skins
    };

    /// The header counts a model chunk's layout is held to.
    struct Counts
    {
        uint32_t textures = 0, particles = 0, lights = 0, materials = 0, skinProfiles = 0;
    };

    /// One chunk id (or header array) of one file kind and version range: the layout of its data.
    struct ChunkInfo
    {
        FileKind kind;
        Scope scope;
        uint32_t tag;        ///< Chunk: the tag as the file's first four bytes read; Header: the array's offset
        uint16_t version;    ///< the first version it holds for (model: the MD20 version; .phys: the PHYS version)
        uint16_t versionMax; ///< the last
        uint32_t recordSize; ///< the data is whole records of this size (0: no records)
        uint32_t fixedSize;  ///< the data is exactly this size (0: any)
        CountOf count;       ///< the records number this header count
        bool padded;         ///< the data is padded to 16 bytes after its records
        bool array;          ///< the data starts with a count and an offset from the chunk to its records
        const char* name;    ///< a descriptive name of the chunk, as reports show it
    };

    /// The version range of the kinds a version does not distinguish.
    inline constexpr uint16_t kAnyVersion = 0xFFFF;

    namespace tables
    {
        constexpr ChunkInfo ModelRow(const char (&tag)[5], uint32_t recordSize, uint32_t fixedSize, CountOf count,
                                     bool padded, bool array, const char* name)
        {
            return {FileKind::Model, Scope::Chunk, Tag(tag, TagOrder::AsRead), kFirstNewer, kLastNewer, recordSize,
                    fixedSize, count, padded, array, name};
        }

        /// An MD20 header array: its offset in the header and its record size.
        struct HeaderArray
        {
            uint32_t offset;
            uint32_t record;
            const char* name;
        };

        /// The arrays whose records the client and newer models lay out alike (the cameras at 0x110 and the
        /// particle emitters at 0x128 differ).
        inline constexpr HeaderArray kSharedHeaderArrays[] = {
            {0x08, 1, "Name"},                {0x14, 4, "GlobalLoops"},
            {0x1C, 0x40, "Sequences"},        {0x24, 2, "SequenceLookup"},
            {0x2C, 0x58, "Bones"},            {0x34, 2, "KeyBoneLookup"},
            {0x3C, 0x30, "Vertices"},         {0x48, 0x28, "Colors"},
            {0x50, 0x10, "Textures"},         {0x58, 0x14, "TextureWeights"},
            {0x60, 0x3C, "TextureTransforms"}, {0x68, 2, "TextureReplacements"},
            {0x70, 4, "Materials"},           {0x78, 2, "BoneCombos"},
            {0x80, 2, "TextureCombos"},       {0x88, 2, "TextureCoordCombos"},
            {0x90, 2, "TextureWeightCombos"}, {0x98, 2, "TextureTransformCombos"},
            {0xD8, 2, "CollisionIndices"},    {0xE0, 12, "CollisionPositions"},
            {0xE8, 12, "CollisionNormals"},   {0xF0, 0x28, "Attachments"},
            {0xF8, 2, "AttachmentLookup"},    {0x100, 0x24, "Events"},
            {0x108, 0x9C, "Lights"},          {0x118, 2, "CameraLookup"},
            {0x120, 0xB0, "Ribbons"},         {0x130, 2, "TextureCombinerCombos"},
        };

        inline constexpr size_t kSharedHeaderCount = sizeof kSharedHeaderArrays / sizeof kSharedHeaderArrays[0];

        constexpr ChunkInfo HeaderRow(uint16_t from, uint16_t to, uint32_t offset, uint32_t recordSize, const char* name)
        {
            return {FileKind::Model, Scope::Header, offset, from, to, recordSize, 0, CountOf::None, false, false, name};
        }

        constexpr std::array<ChunkInfo, kSharedHeaderCount + 2> HeaderRows(uint16_t from, uint16_t to, uint32_t camera,
                                                                          uint32_t particle)
        {
            std::array<ChunkInfo, kSharedHeaderCount + 2> rows{};
            for (size_t i = 0; i < kSharedHeaderCount; ++i)
                rows[i] = HeaderRow(from, to, kSharedHeaderArrays[i].offset, kSharedHeaderArrays[i].record,
                                    kSharedHeaderArrays[i].name);
            rows[kSharedHeaderCount] = HeaderRow(from, to, 0x110, camera, "Cameras");
            rows[kSharedHeaderCount + 1] = HeaderRow(from, to, 0x128, particle, "Particles");
            return rows;
        }
    }

    /// The arrays of the MD20 header by the header offset of each, for the client's version and for 272 to 274. Particle
    /// emitters are kNewerParticleSize from 264 too when the header sets global flag 0x200.
    inline constexpr auto kHeaderArraysV264 = tables::HeaderRows(kClientVersion, kClientVersion, kClientCameraSize, kClientParticleSize);
    inline constexpr auto kHeaderArraysV272 = tables::HeaderRows(kFirstNewer, kLastNewer, kNewerCameraSize, kNewerParticleSize);

    /// The chunks of a chunked model (MD21), versions 272 to 274.
    inline constexpr std::array kModelChunks{
        tables::ModelRow("MD21", 0, 0, CountOf::None, false, false, "ModelData"),
        tables::ModelRow("SFID", 4, 0, CountOf::SkinProfilesAtLeast, false, false, "SkinFileIds"),
        tables::ModelRow("TXID", 4, 0, CountOf::Textures, false, false, "TextureFileIds"),
        tables::ModelRow("AFID", 8, 0, CountOf::None, false, false, "AnimFileIds"),
        tables::ModelRow("SKID", 0, 4, CountOf::None, false, false, "SkeletonFileId"),
        tables::ModelRow("GPID", 4, 0, CountOf::Particles, false, false, "ParticleGeometryModelIds"),
        tables::ModelRow("RPID", 4, 0, CountOf::Particles, false, false, "ParticleRecursionModelIds"),
        tables::ModelRow("EXPT", 12, 0, CountOf::Particles, false, false, "ParticleExtrasV1"),
        tables::ModelRow("EXP2", 0x1C, 0, CountOf::Particles, true, true, "ParticleExtras"),
        tables::ModelRow("BFID", 4, 0, CountOf::None, false, false, "BoneFileIds"),
        tables::ModelRow("PFID", 0, 4, CountOf::None, false, false, "PhysicsFileId"),
        tables::ModelRow("PFDC", 0, 0, CountOf::None, false, false, "InlinePhysics"),
        tables::ModelRow("LDV1", 0, 16, CountOf::None, false, false, "LodData"),
        tables::ModelRow("TXAC", 2, 0, CountOf::MaterialsAndParticles, false, false, "MaterialExtras"),
        tables::ModelRow("PGD1", 2, 0, CountOf::Particles, true, true, "ParticleGeosets"),
        tables::ModelRow("PABC", 2, 0, CountOf::None, true, true, "ParentSequenceBlacklist"),
        tables::ModelRow("PADC", 0x14, 0, CountOf::None, true, true, "ParentTextureWeights"),
        tables::ModelRow("PSBC", 0x1C, 0, CountOf::None, true, true, "ParentSequenceBounds"),
        tables::ModelRow("PEDC", 0x0C, 0, CountOf::None, true, true, "ParentEventTracks"),
        tables::ModelRow("EDGF", 0x18, 0, CountOf::None, true, false, "EdgeFade"),
        tables::ModelRow("NERF", 0, 16, CountOf::None, false, false, "AlphaByDistance"),
        tables::ModelRow("DETL", 12, 0, CountOf::Lights, true, false, "LightDetails"),
        tables::ModelRow("TEXL", 16, 0, CountOf::Lights, false, false, "TexturedLights"),
        tables::ModelRow("DBOC", 16, 0, CountOf::None, false, false, "Dboc"),
        tables::ModelRow("AFRA", 16, 0, CountOf::None, false, false, "Afra"),
        tables::ModelRow("DPIV", 32, 0, CountOf::None, false, false, "Dpiv"),
        tables::ModelRow("PCOL", 0, 0, CountOf::None, false, false, "HousingCollision"),
        tables::ModelRow("WFV1", 0, 16, CountOf::None, false, false, "WaterfallV1"),
        tables::ModelRow("WFV2", 0, 64, CountOf::None, false, false, "WaterfallV2"),
        tables::ModelRow("WFV3", 0, 0, CountOf::None, false, false, "WaterfallV3"),
    };

    /// The row of a chunk id or header offset in `rows` for a scope and version, or null.
    inline const ChunkInfo* FindIn(std::span<const ChunkInfo> rows, Scope scope, uint32_t tag, uint32_t version)
    {
        for (const ChunkInfo& row : rows)
            if (row.scope == scope && row.tag == tag && version >= row.version && version <= row.versionMax)
                return &row;
        return nullptr;
    }

    namespace tables
    {
        inline uint32_t Read32(std::span<const uint8_t> data, size_t at)
        {
            uint32_t v = 0;
            std::memcpy(&v, data.data() + at, 4);
            return v;
        }
    }

    /// Why a chunk's data does not match its row's layout, or null. `counts` are the header counts the chunk's
    /// records are held to (CountOf).
    inline const char* LayoutProblem(const ChunkInfo& info, std::span<const uint8_t> data, const Counts& counts = {})
    {
        const size_t size = data.size();
        if (info.fixedSize)
            return size == info.fixedSize ? nullptr : "size is not the fixed size";
        if (!info.recordSize)
            return nullptr;
        uint32_t want = 0;
        switch (info.count)
        {
        case CountOf::Textures: want = counts.textures; break;
        case CountOf::Particles: want = counts.particles; break;
        case CountOf::Lights: want = counts.lights; break;
        case CountOf::MaterialsAndParticles: want = counts.materials + counts.particles; break;
        default: break;
        }
        if (info.array)
        {
            if (size < 8)
                return "no count and offset";
            const uint32_t n = tables::Read32(data, 0), at = tables::Read32(data, 4);
            if (n && (at < 8 || at > size || (size - at) / info.recordSize < n))
                return "records outside the chunk";
            if (info.count != CountOf::None && n != want)
                return "record count is not the header's";
            return nullptr;
        }
        if (info.count == CountOf::SkinProfilesAtLeast)
            return size % info.recordSize == 0 && size / info.recordSize >= counts.skinProfiles
                       ? nullptr
                       : "fewer ids than skin profiles";
        if (info.count != CountOf::None)
        {
            const size_t need = static_cast<size_t>(want) * info.recordSize;
            const bool holds = size == need || (info.padded && size == (need + 15) / 16 * 16);
            return holds ? nullptr : "record count is not the header's";
        }
        return size % info.recordSize == 0 || (info.padded && size % 16 == 0) ? nullptr : "size is not whole records";
    }
}
