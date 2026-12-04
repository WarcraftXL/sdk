// SPDX-License-Identifier: GPL-3.0-or-later
// The files that go with a model: skin profiles and distance skins (.skin, _lodNN.skin), sequence keys (.anim),
// skeletons (.skel), bone sets (.bone), their chunk tables and names, and the lookup over every table of a model's
// files, the physics file's included (M2Phys.hpp).

#pragma once

#include "wxl/formats/M2Format.hpp"
#include "wxl/formats/M2Phys.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

/// What a model's side files hold, as stored (see M2Format.hpp for the conventions).
namespace wxl::formats::m2
{
    // Skin profiles and distance skins.

    /// A skin file starts with this magic ('SKIN').
    inline constexpr uint32_t kMagicSKIN = Tag("SKIN", TagOrder::AsRead);

    /// A skin's records: a section is M2SkinSection (0x30 bytes), a batch is 0x18 bytes; a skin's vertex and index
    /// entries are 16-bit, a bone entry 4 bytes, a shadow batch 0x0C bytes.
    inline constexpr uint32_t kSkinSectionSize = 0x30, kSkinBatchSize = 0x18, kSkinShadowBatchSize = 0x0C;

    /// The header of a skin file; offsets in its arrays are from the start of the file. The client's header ends at
    /// 0x30; newer skins add the shadow batches.
    struct SkinHeader
    {
        uint32_t magic;          // 0x00  kMagicSKIN
        uint32_t vertexCount;    // 0x04  vertexLookup: u16 indices into the model's vertices
        uint32_t vertexAt;       // 0x08
        uint32_t indexCount;     // 0x0C  indices: u16 indices into vertexLookup
        uint32_t indexAt;        // 0x10
        uint32_t boneCount;      // 0x14  bones: 4 bytes each
        uint32_t boneAt;         // 0x18
        uint32_t sectionCount;   // 0x1C  sections: M2SkinSection
        uint32_t sectionAt;      // 0x20
        uint32_t batchCount;     // 0x24  batches: kSkinBatchSize bytes each
        uint32_t batchAt;        // 0x28
        uint32_t vertexOffset;   // 0x2C  see below
        uint32_t shadowCount;    // 0x30  newer skins only
        uint32_t shadowAt;       // 0x34
    };

    /// The size of the client's skin header (up to and with vertexOffset) and of a newer one.
    inline constexpr uint32_t kSkinHeaderSize = 0x30, kSkinHeaderSizeNewer = 0x38;

    // SkinHeader::vertexOffset: in a profile, the bone budget it was made for (0 in newer ones); in a distance skin,
    // the first of the model's vertices its lookup counts from (its level's vertices follow the levels before it in
    // the model's vertex array).

    static_assert(sizeof(SkinHeader) == kSkinHeaderSizeNewer, "SkinHeader");
    static_assert(offsetof(SkinHeader, batchAt) == 0x28 && offsetof(SkinHeader, vertexOffset) == 0x2C, "SkinHeader");

    /// The levels of detail of a chunked model: the LDV1 chunk (16 bytes), and the distance skins it counts. A model
    /// has at most kMaxLodLevels levels, the base included.
    inline constexpr uint32_t kMaxLodLevels = 4;

#pragma pack(push, 1)
    struct LodData
    {
        uint16_t flags;           // 0x00  0, 4, 8 or 12 in the shipped files
        uint16_t count;           // 0x02  levels, the base included
        float    factor;          // 0x04
        uint8_t  particleBoneLod[4]; // 0x08  per level, the shift of the bone flag (kBoneFlagParticleHideBase) that hides an emitter
        uint32_t tail;            // 0x0C
    };
#pragma pack(pop)

    static_assert(sizeof(LodData) == 16, "LodData");

    /// The bone flag a distance level shifts to hide a particle emitter: kBoneFlagParticleHideBase << shift.
    inline constexpr uint32_t kBoneFlagParticleHideBase = 0x10000u;

    /// A distance skin's place in SFID (the skin file ids): the profiles first, then the distance skins, level 1 first.
    constexpr uint32_t LodSkinIndex(uint32_t profiles, uint32_t level) { return profiles + level - 1; }

    // File names.

    namespace naming
    {
        constexpr char Lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

        inline bool EndsWith(std::string_view name, std::string_view suffix)
        {
            if (name.size() < suffix.size())
                return false;
            const size_t at = name.size() - suffix.size();
            for (size_t i = 0; i < suffix.size(); ++i)
                if (Lower(name[at + i]) != suffix[i])
                    return false;
            return true;
        }

        /// The model's name without its .m2 (any letter case).
        inline std::string_view Stem(std::string_view model)
        {
            if (EndsWith(model, ".m2"))
                model.remove_suffix(3);
            return model;
        }

        inline void AppendNumber(std::string& out, uint32_t value, size_t digits)
        {
            const std::string number = std::to_string(value);
            out.append(number.size() < digits ? digits - number.size() : 0, '0');
            out += number;
        }
    }

    /// The file of skin profile `profile`: <model>NN.skin (two digits at least).
    inline std::string SkinFileName(std::string_view model, uint32_t profile)
    {
        std::string out(naming::Stem(model));
        naming::AppendNumber(out, profile, 2);
        return out + ".skin";
    }

    /// The file of distance level `level` (1 to kMaxLodLevels - 1): <model>_lodNN.skin.
    inline std::string LodSkinFileName(std::string_view model, uint32_t level)
    {
        std::string out(naming::Stem(model));
        out += "_lod";
        naming::AppendNumber(out, level, 2);
        return out + ".skin";
    }

    /// The file of the keys of animation `animId`, variation `variation`: <model>IIII-VV.anim.
    inline std::string AnimFileName(std::string_view model, uint32_t animId, uint32_t variation)
    {
        std::string out(naming::Stem(model));
        naming::AppendNumber(out, animId, 4);
        out += '-';
        naming::AppendNumber(out, variation, 2);
        return out + ".anim";
    }

    /// The kind a file name gives, in any letter case (x.m2, x00.skin, x_lod01.skin, x0001-00.anim, x.skel, x.bone,
    /// x.phys); false for another file. A .skin whose name ends in _lod and two more characters is a distance skin.
    inline bool KindOf(std::string_view name, FileKind& kind)
    {
        if (naming::EndsWith(name, ".skin"))
        {
            const bool lod = name.size() >= 11 && naming::EndsWith(name.substr(0, name.size() - 7), "_lod");
            return kind = lod ? FileKind::LodSkin : FileKind::Skin, true;
        }
        static constexpr struct
        {
            std::string_view suffix;
            FileKind kind;
        } kSuffixes[] = {{".m2", FileKind::Model}, {".anim", FileKind::Anim}, {".skel", FileKind::Skel},
                         {".bone", FileKind::Bone}, {".phys", FileKind::Phys}};
        for (const auto& s : kSuffixes)
            if (naming::EndsWith(name, s.suffix))
                return kind = s.kind, true;
        return false;
    }

    /// The kind's name as reports show it ("m2", "skin", "lod_skin", "anim", "skel", "bone", "phys"; "?" for Count).
    inline const char* KindName(FileKind kind)
    {
        static constexpr const char* kNames[] = {"m2", "skin", "lod_skin", "anim", "skel", "bone", "phys"};
        return kind < FileKind::Count ? kNames[static_cast<size_t>(kind)] : "?";
    }

    /// How the kind's chunk tags are stored: physics reversed, the model files as read.
    constexpr TagOrder TagOrderOf(FileKind kind)
    {
        return kind == FileKind::Phys ? TagOrder::Reversed : TagOrder::AsRead;
    }

    // Chunk tables.

    namespace tables
    {
        constexpr ChunkInfo SkinRow(FileKind kind, uint32_t offset, uint32_t recordSize, const char* name)
        {
            return {kind, Scope::Header, offset, 0, kAnyVersion, recordSize, 0, CountOf::None, false, false, name};
        }

        /// The raw key file's one block, counted under kRawAnimTag.
        constexpr ChunkInfo RawAnimRow()
        {
            return {FileKind::Anim, Scope::Chunk, 0, 0, kAnyVersion, 0, 0, CountOf::None, false, false, "AnimKeys"};
        }

        constexpr ChunkInfo FileRow(FileKind kind, const char (&tag)[5], uint16_t from, uint16_t to, uint32_t recordSize,
                                    uint32_t fixedSize, const char* name)
        {
            return {kind, Scope::Chunk, Tag(tag, TagOrder::AsRead), from, to, recordSize, fixedSize, CountOf::None, false,
                    false, name};
        }
    }

    /// The arrays of a skin profile's header by header offset. Newer skins add the shadow batches at 0x30.
    inline constexpr std::array kSkinArrays{
        tables::SkinRow(FileKind::Skin, 0x04, 2, "VertexLookup"),
        tables::SkinRow(FileKind::Skin, 0x0C, 2, "Indices"),
        tables::SkinRow(FileKind::Skin, 0x14, 4, "BoneIndices"),
        tables::SkinRow(FileKind::Skin, 0x1C, kSkinSectionSize, "Sections"),
        tables::SkinRow(FileKind::Skin, 0x24, kSkinBatchSize, "Batches"),
        tables::SkinRow(FileKind::Skin, 0x30, kSkinShadowBatchSize, "ShadowBatches"),
    };

    /// The arrays of a distance skin's header: the same layout as a profile's, never read by the client.
    inline constexpr std::array kLodSkinArrays{
        tables::SkinRow(FileKind::LodSkin, 0x04, 2, "LodVertexLookup"),
        tables::SkinRow(FileKind::LodSkin, 0x0C, 2, "LodIndices"),
        tables::SkinRow(FileKind::LodSkin, 0x14, 4, "LodBoneIndices"),
        tables::SkinRow(FileKind::LodSkin, 0x1C, kSkinSectionSize, "LodSections"),
        tables::SkinRow(FileKind::LodSkin, 0x24, kSkinBatchSize, "LodBatches"),
        tables::SkinRow(FileKind::LodSkin, 0x30, kSkinShadowBatchSize, "LodShadowBatches"),
    };

    /// The tag a raw key file (the client's .anim, no chunks) is counted under: the whole file is one block of keys.
    inline constexpr uint32_t kRawAnimTag = 0;

    /// The chunks of a key file: the raw layout, or chunks around it (AFM2 the model's keys, AFSA the attachments',
    /// AFSB the bones').
    inline constexpr std::array kAnimChunks{
        tables::RawAnimRow(),
        tables::FileRow(FileKind::Anim, "AFM2", 0, kAnyVersion, 0, 0, "ModelAnimKeys"),
        tables::FileRow(FileKind::Anim, "AFSA", 0, kAnyVersion, 0, 0, "AttachmentAnimKeys"),
        tables::FileRow(FileKind::Anim, "AFSB", 0, kAnyVersion, 0, 0, "BoneAnimKeys"),
    };

    /// The chunks of a skeleton file: what newer models moved out of MD20, offsets from each chunk's data.
    inline constexpr std::array kSkelChunks{
        tables::FileRow(FileKind::Skel, "SKL1", 0, kAnyVersion, 0, 0, "SkeletonHeader"),
        tables::FileRow(FileKind::Skel, "SKA1", 0, kAnyVersion, 0, 0, "SkeletonAttachments"),
        tables::FileRow(FileKind::Skel, "SKB1", 0, kAnyVersion, 0, 0, "SkeletonBones"),
        tables::FileRow(FileKind::Skel, "SKS1", 0, kAnyVersion, 0, 0, "SkeletonSequences"),
        tables::FileRow(FileKind::Skel, "SKPD", 0, kAnyVersion, 0, 16, "SkeletonParent"),
        tables::FileRow(FileKind::Skel, "AFID", 0, kAnyVersion, 8, 0, "SkeletonAnimFileIds"),
        tables::FileRow(FileKind::Skel, "BFID", 0, kAnyVersion, 4, 0, "SkeletonBoneFileIds"),
    };

    /// A bone set file starts with its version (a u32, 1) and the chunks follow: bone ids (u16 each) and their
    /// matrices (64 bytes each, sixteen floats).
    inline constexpr uint32_t kBoneFileHeaderSize = 4;

    inline constexpr std::array kBoneChunks{
        tables::FileRow(FileKind::Bone, "BIDA", 1, 1, 2, 0, "BoneIds"),
        tables::FileRow(FileKind::Bone, "BOMT", 1, 1, 64, 0, "BoneMatrices"),
    };

    /// The row of a chunk id (or header array offset) in a file kind, scope and version (the MD20 version for a model,
    /// the PHYS version for a physics file, the file's own for a bone set; any for the others), or null.
    inline const ChunkInfo* Find(FileKind kind, Scope scope, uint32_t tag, uint32_t version)
    {
        switch (kind)
        {
        case FileKind::Model:
            if (scope == Scope::Chunk)
                return FindIn(kModelChunks, scope, tag, version);
            if (const ChunkInfo* row = FindIn(kHeaderArraysV264, scope, tag, version))
                return row;
            return FindIn(kHeaderArraysV272, scope, tag, version);
        case FileKind::Skin:
            return FindIn(kSkinArrays, scope, tag, version);
        case FileKind::LodSkin:
            return FindIn(kLodSkinArrays, scope, tag, version);
        case FileKind::Anim:
            return FindIn(kAnimChunks, scope, tag, version);
        case FileKind::Skel:
            return FindIn(kSkelChunks, scope, tag, version);
        case FileKind::Bone:
            return FindIn(kBoneChunks, scope, tag, version);
        case FileKind::Phys:
            return FindIn(phys::kPhysChunks, scope, tag, version);
        default:
            return nullptr;
        }
    }
}
