// SPDX-License-Identifier: GPL-3.0-or-later
// A translation unit of wxl-formats-check.exe: the model file tables (M2Format.hpp, M2Files.hpp, M2Phys.hpp), the terrain
// file tables (AdtFormat.hpp), and the draw tag and the skin-sheet recipe the model extension shares with the renderer,
// on made-up bytes.

#include "wxl/formats/AdtFormat.hpp"
#include "wxl/formats/Chunks.hpp"
#include "wxl/formats/M2Files.hpp"
#include "wxl/formats/M2Format.hpp"
#include "wxl/formats/M2Phys.hpp"
#include "wxl/m2/DrawTag.hpp"
#include "wxl/m2/SkinSheetRecipe.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <tuple>
#include <vector>

namespace
{
    int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    namespace fmt = wxl::formats;

    void Put(std::vector<uint8_t>& out, const char (&tag)[5], const std::vector<uint8_t>& data,
             fmt::TagOrder order = fmt::TagOrder::Reversed)
    {
        const uint32_t head[2] = { fmt::Tag(tag, order), static_cast<uint32_t>(data.size()) };
        out.insert(out.end(), reinterpret_cast<const uint8_t*>(head), reinterpret_cast<const uint8_t*>(head) + 8);
        out.insert(out.end(), data.begin(), data.end());
    }

    namespace m2 = wxl::formats::m2;
    namespace m2phys = wxl::formats::m2::phys;
    namespace adt = wxl::formats::adt;

    static_assert(m2::kClientVersion == 264 && m2::kFirstNewer == 272 && m2::kLastNewer == 274);
    static_assert(m2::kTagMD21 == 0x3132444D && m2::kMagicSKIN == 0x4E494B53);
    static_assert(m2::kClientParticleSize == 0x1DC && m2::kNewerParticleSize == 0x1EC);
    static_assert(m2::kClientCameraSize == 0x64 && m2::kNewerCameraSize == 0x74);
    static_assert(m2::kClientCameraSize == m2::kCameraFovOffset + 4 && m2::kNewerCameraSize == m2::kCameraFovOffset + m2::kTrackSize);
    static_assert(m2::kCameraTrackOffsets[0] == 0x0C && m2::kCameraTrackOffsets[1] == 0x2C && m2::kCameraTrackOffsets[2] == 0x4C);
    static_assert(m2::kFirstSecondFlags == 274 && m2::kBatchFlags2Projected == 0x2);
    static_assert(m2::kBatchShaderEffectFlag == 0x8000 && m2::kBatchShaderEffectMask == 0x7FFF && m2::kBoneFlagPhysics == 0x400);
    static_assert(m2::kSkinSectionSize == sizeof(m2::M2SkinSection) && m2::kSkinBatchSize == 0x18);
    static_assert(sizeof(m2::SkinHeader) == m2::kSkinHeaderSizeNewer && m2::kSkinHeaderSize == 0x30);
    static_assert(sizeof(m2::LodData) == 16 && m2::kMaxLodLevels == 4 && m2::LodSkinIndex(2, 1) == 2 && m2::LodSkinIndex(2, 3) == 4);
    static_assert(m2::kModelChunks.size() == 30 && m2::kHeaderArraysV264.size() == 30 && m2::kHeaderArraysV272.size() == 30);
    static_assert(m2::TagOrderOf(m2::FileKind::Phys) == fmt::TagOrder::Reversed && m2::TagOrderOf(m2::FileKind::Skel) == fmt::TagOrder::AsRead);
    static_assert(adt::kVersion == 18 && adt::kRootCellHeaderSize == 0x80 && adt::kEditorCellHeaderSize == 0x40);
    static_assert(adt::kEditorLayerHeaderSize == 0x20 && adt::kCellsPerTile == 256);
    static_assert(adt::VersionTag(adt::FileKind::Tex) == fmt::Tag("TXVR") && adt::VersionTag(adt::FileKind::Root) == fmt::Tag("MVER"));

    void M2Tables()
    {
        // The tables are keyed without a duplicate, each row in its own kind.
        std::set<std::tuple<m2::FileKind, m2::Scope, uint32_t, uint32_t>> keys;
        bool unique = true, ownKind = true;
        for (const m2::ChunkInfo& row : m2::kModelChunks)
        {
            unique = keys.insert({ row.kind, row.scope, row.tag, row.version }).second && unique;
            ownKind = ownKind && row.kind == m2::FileKind::Model && row.scope == m2::Scope::Chunk;
            ownKind = ownKind && row.version == m2::kFirstNewer && row.versionMax == m2::kLastNewer;
        }
        for (const auto* table : { &m2::kHeaderArraysV264, &m2::kHeaderArraysV272 })
            for (const m2::ChunkInfo& row : *table)
            {
                unique = keys.insert({ row.kind, row.scope, row.tag, row.version }).second && unique;
                ownKind = ownKind && row.kind == m2::FileKind::Model && row.scope == m2::Scope::Header;
            }
        for (const m2::ChunkInfo& row : m2phys::kPhysChunks)
        {
            unique = keys.insert({ row.kind, row.scope, row.tag, row.version }).second && unique;
            ownKind = ownKind && row.kind == m2::FileKind::Phys && row.scope == m2::Scope::Chunk;
        }
        CHECK(unique && ownKind);

        // The header arrays: by offset and version, the camera and particle records longer from 272.
        const m2::ChunkInfo* cameras = m2::Find(m2::FileKind::Model, m2::Scope::Header, 0x110, 264);
        CHECK(cameras && cameras->recordSize == 0x64 && std::strcmp(cameras->name, "Cameras") == 0);
        for (const uint32_t version : { 272u, 273u, 274u })
        {
            const m2::ChunkInfo* newer = m2::Find(m2::FileKind::Model, m2::Scope::Header, 0x110, version);
            CHECK(newer && newer->recordSize == 0x74);
            const m2::ChunkInfo* particles = m2::Find(m2::FileKind::Model, m2::Scope::Header, 0x128, version);
            CHECK(particles && particles->recordSize == 0x1EC);
        }
        CHECK(m2::Find(m2::FileKind::Model, m2::Scope::Header, 0x128, 264)->recordSize == 0x1DC);
        CHECK(!m2::Find(m2::FileKind::Model, m2::Scope::Header, 0x110, 270) && !m2::Find(m2::FileKind::Model, m2::Scope::Header, 0x110, 275));
        CHECK(!m2::Find(m2::FileKind::Model, m2::Scope::Header, 0x3D, 264)); // not an array's offset
        const m2::ChunkInfo* sequences = m2::Find(m2::FileKind::Model, m2::Scope::Header, offsetof(m2::M2Header, sequences), 264);
        CHECK(sequences && sequences->recordSize == sizeof(m2::M2Sequence));
        CHECK(m2::Find(m2::FileKind::Model, m2::Scope::Header, offsetof(m2::M2Header, vertices), 272)->recordSize == 0x30);
        CHECK(m2::Find(m2::FileKind::Model, m2::Scope::Header, offsetof(m2::M2Header, textureCombinerCombos), 272)->recordSize == 2);

        // The MD21 chunks: a row per tag, in a version, in the right scope.
        CHECK(m2::Find(m2::FileKind::Model, m2::Scope::Chunk, fmt::Tag("MD21", fmt::TagOrder::AsRead), 272) != nullptr);
        CHECK(m2::Find(m2::FileKind::Model, m2::Scope::Chunk, fmt::Tag("WFV2", fmt::TagOrder::AsRead), 274)->fixedSize == 64);
        CHECK(!m2::Find(m2::FileKind::Model, m2::Scope::Chunk, fmt::Tag("MD21", fmt::TagOrder::AsRead), 264));
        CHECK(!m2::Find(m2::FileKind::Model, m2::Scope::Chunk, fmt::Tag("MD21"), 272)); // the tag as read, not reversed

        // A chunk's layout against the header counts.
        m2::Counts counts;
        counts.skinProfiles = 2, counts.textures = 3, counts.particles = 1, counts.lights = 1, counts.materials = 2;
        const auto chunk = [](const char (&tag)[5]) { return m2::Find(m2::FileKind::Model, m2::Scope::Chunk, fmt::Tag(tag, fmt::TagOrder::AsRead), 272); };
        const auto problem = [&](const char (&tag)[5], std::size_t size) { return m2::LayoutProblem(*chunk(tag), std::vector<uint8_t>(size), counts); };
        CHECK(!problem("SFID", 8) && !problem("SFID", 12) && problem("SFID", 4) && problem("SFID", 10)); // the profiles, then more
        CHECK(!problem("TXID", 12) && problem("TXID", 8));
        CHECK(!problem("SKID", 4) && problem("SKID", 8));
        CHECK(!problem("LDV1", 16) && problem("LDV1", 12));
        CHECK(!problem("DETL", 12) && !problem("DETL", 16) && problem("DETL", 20)); // padded to 16
        CHECK(!problem("TXAC", 6) && problem("TXAC", 4));                           // materials and particles
        CHECK(!problem("EDGF", 0x18) && !problem("EDGF", 0x20) && problem("EDGF", 0x19));
        CHECK(!problem("PCOL", 0) && !problem("PCOL", 123)); // free-sized
        std::vector<uint8_t> array(8 + 0x1C, 0);
        const uint32_t head[2] = { 1, 8 }; // one record 8 bytes in
        std::memcpy(array.data(), head, 8);
        CHECK(!m2::LayoutProblem(*chunk("EXP2"), array, counts));
        counts.particles = 2;
        CHECK(m2::LayoutProblem(*chunk("EXP2"), array, counts) != nullptr);
        array.resize(8 + 0x10);
        counts.particles = 1;
        CHECK(m2::LayoutProblem(*chunk("EXP2"), array, counts) != nullptr); // the record is cut
        CHECK(m2::LayoutProblem(*chunk("EXP2"), std::vector<uint8_t>(4), counts) != nullptr);

        // A chunked model as a file: every chunk is found and holds its layout.
        std::vector<uint8_t> file;
        Put(file, "MD21", std::vector<uint8_t>(16), fmt::TagOrder::AsRead);
        Put(file, "SFID", std::vector<uint8_t>(8), fmt::TagOrder::AsRead);
        Put(file, "TXID", std::vector<uint8_t>(12), fmt::TagOrder::AsRead);
        Put(file, "SKID", std::vector<uint8_t>(4), fmt::TagOrder::AsRead);
        counts.particles = 0;
        int seen = 0;
        for (const fmt::Chunk& c : fmt::Chunks(file))
        {
            const m2::ChunkInfo* row = m2::Find(m2::FileKind::Model, m2::Scope::Chunk, c.tag, 273);
            CHECK(row && !m2::LayoutProblem(*row, c.data, counts));
            ++seen;
        }
        CHECK(seen == 4);
    }

    void M2Files()
    {
        // Skin profiles and distance skins share one header layout.
        for (const m2::FileKind kind : { m2::FileKind::Skin, m2::FileKind::LodSkin })
        {
            CHECK(m2::Find(kind, m2::Scope::Header, 0x04, 0)->recordSize == 2);
            CHECK(m2::Find(kind, m2::Scope::Header, 0x14, 0)->recordSize == 4);
            CHECK(m2::Find(kind, m2::Scope::Header, 0x1C, 0)->recordSize == 0x30);
            CHECK(m2::Find(kind, m2::Scope::Header, 0x24, 0)->recordSize == 0x18);
            CHECK(m2::Find(kind, m2::Scope::Header, 0x30, 0)->recordSize == 0x0C);
            CHECK(!m2::Find(kind, m2::Scope::Header, 0x2C, 0));
        }
        CHECK(m2::Find(m2::FileKind::Skin, m2::Scope::Header, offsetof(m2::SkinHeader, sectionCount), 0) != nullptr);
        CHECK(m2::Find(m2::FileKind::Skin, m2::Scope::Header, offsetof(m2::SkinHeader, shadowCount), 0) != nullptr);

        // Key, skeleton and bone files.
        CHECK(m2::Find(m2::FileKind::Anim, m2::Scope::Chunk, m2::kRawAnimTag, 0) != nullptr);
        for (const char* tag : { "AFM2", "AFSA", "AFSB" })
        {
            char text[5];
            std::memcpy(text, tag, 5);
            CHECK(m2::Find(m2::FileKind::Anim, m2::Scope::Chunk, fmt::Tag(text, fmt::TagOrder::AsRead), 0) != nullptr);
        }
        const auto skel = [](const char (&tag)[5]) { return m2::Find(m2::FileKind::Skel, m2::Scope::Chunk, fmt::Tag(tag, fmt::TagOrder::AsRead), 0); };
        CHECK(skel("SKL1") && skel("SKA1") && skel("SKB1") && skel("SKS1") && !skel("SKS2"));
        CHECK(skel("SKPD")->fixedSize == 16 && skel("AFID")->recordSize == 8 && skel("BFID")->recordSize == 4);
        const auto bone = [](const char (&tag)[5], uint32_t version) { return m2::Find(m2::FileKind::Bone, m2::Scope::Chunk, fmt::Tag(tag, fmt::TagOrder::AsRead), version); };
        CHECK(bone("BIDA", 1)->recordSize == 2 && bone("BOMT", 1)->recordSize == 64 && !bone("BIDA", 2) && !bone("BIDA", 0));
        CHECK(m2::kBoneFileHeaderSize == 4);

        // Names.
        m2::FileKind kind = m2::FileKind::Anim;
        CHECK(m2::KindOf("creature\\bear\\Bear.M2", kind) && kind == m2::FileKind::Model);
        CHECK(m2::KindOf("bear00.skin", kind) && kind == m2::FileKind::Skin);
        CHECK(m2::KindOf("bear_lod01.skin", kind) && kind == m2::FileKind::LodSkin);
        CHECK(m2::KindOf("BEAR_LOD02.SKIN", kind) && kind == m2::FileKind::LodSkin);
        CHECK(m2::KindOf("lod.skin", kind) && kind == m2::FileKind::Skin);
        CHECK(m2::KindOf("bear0001-00.anim", kind) && kind == m2::FileKind::Anim);
        CHECK(m2::KindOf("bear.skel", kind) && kind == m2::FileKind::Skel);
        CHECK(m2::KindOf("bear.bone", kind) && kind == m2::FileKind::Bone);
        CHECK(m2::KindOf("bear.phys", kind) && kind == m2::FileKind::Phys);
        CHECK(!m2::KindOf("bear.blp", kind) && !m2::KindOf("m2", kind) && !m2::KindOf("", kind));
        CHECK(m2::SkinFileName("creature\\bear\\bear.m2", 0) == "creature\\bear\\bear00.skin");
        CHECK(m2::SkinFileName("bear", 12) == "bear12.skin");
        CHECK(m2::LodSkinFileName("Bear.M2", 1) == "Bear_lod01.skin");
        CHECK(m2::AnimFileName("bear.m2", 4, 1) == "bear0004-01.anim");
        CHECK(m2::AnimFileName("bear", 1234, 0) == "bear1234-00.anim");
        CHECK(m2::KindOf(m2::SkinFileName("bear", 0), kind) && kind == m2::FileKind::Skin);
        CHECK(m2::KindOf(m2::LodSkinFileName("bear", 3), kind) && kind == m2::FileKind::LodSkin);
        CHECK(m2::KindOf(m2::AnimFileName("bear", 0, 0), kind) && kind == m2::FileKind::Anim);
        CHECK(std::strcmp(m2::KindName(m2::FileKind::LodSkin), "lod_skin") == 0 && std::strcmp(m2::KindName(m2::FileKind::Count), "?") == 0);
    }

    void M2PhysFile()
    {
        CHECK(m2phys::kPhysChunks.size() == 26);
        const auto row = [](const char (&tag)[5], uint32_t version) { return m2::Find(m2::FileKind::Phys, m2::Scope::Chunk, fmt::Tag(tag), version); };
        CHECK(row("PHYS", 6)->fixedSize == 2 && row("PHYT", 6)->fixedSize == 4 && row("PHYV", 6)->recordSize == 4);
        CHECK(row("BODY", 0)->recordSize == 0x1C && row("BODY", 1)->recordSize == 0x1C);
        CHECK(row("BODY", 2)->recordSize == 0x20 && row("BODY", 6)->recordSize == 0x20 && row("BDY2", 0)->recordSize == 0x20);
        CHECK(row("BDY3", 6)->recordSize == 0x2C && row("BDY4", 6)->recordSize == 0x30);
        CHECK(row("SHAP", 6)->recordSize == 0x14 && row("SHP2", 6)->recordSize == 0x20);
        CHECK(row("BOXS", 6)->recordSize == 0x3C && row("CAPS", 6)->recordSize == 0x1C && row("SPHS", 6)->recordSize == 0x10);
        CHECK(row("PLYT", 6) && row("PLYT", 6)->recordSize == 0 && row("JOIN", 6)->recordSize == 0x10);
        CHECK(row("WELJ", 6)->recordSize == 0x68 && row("WLJ2", 6)->recordSize == 0x70 && row("WLJ3", 6)->recordSize == 0x74);
        CHECK(row("SPHJ", 6)->recordSize == 0x1C && row("DSTJ", 6)->recordSize == 0x1C);
        CHECK(row("SHOJ", 3)->recordSize == 0x74 && row("SHJ2", 6)->recordSize == 0x7C);
        CHECK(row("REVJ", 6)->recordSize == 0x70 && row("REV2", 6)->recordSize == 0x78);
        CHECK(row("PRSJ", 6)->recordSize == 0x78 && row("PRS2", 6)->recordSize == 0x80);
        CHECK(!row("BODZ", 6) && !m2::Find(m2::FileKind::Phys, m2::Scope::Chunk, fmt::Tag("PHYS", fmt::TagOrder::AsRead), 6)); // reversed tags

        CHECK(static_cast<int>(m2phys::ShapeType::Polytope) == 3 && static_cast<int>(m2phys::JointType::Distance) == 5);
        m2phys::PolytopeHeader polytope{};
        polytope.vertexCount = 8, polytope.planeCount = 6, polytope.nodeCount = 1;
        CHECK(m2phys::PolytopeDataSize(polytope) == 8 * 12 + 6 * 17 + 4);

        // A file as stored: PHYS first, then the chunks, ending in the padding of an inline chunk.
        std::vector<uint8_t> file;
        Put(file, "PHYS", { 6, 0 });
        Put(file, "PHYT", { 1, 0, 0, 0 });
        Put(file, "BDY4", std::vector<uint8_t>(2 * sizeof(m2phys::BodyV3)));
        Put(file, "SHP2", std::vector<uint8_t>(sizeof(m2phys::Shape)));
        Put(file, "CAPS", std::vector<uint8_t>(sizeof(m2phys::Capsule)));
        Put(file, "JOIN", std::vector<uint8_t>(sizeof(m2phys::Joint)));
        Put(file, "SHOJ", std::vector<uint8_t>(0x74));
        int seen = 0;
        for (const fmt::Chunk& c : fmt::Chunks(file))
        {
            const m2::ChunkInfo* info = m2::Find(m2::FileKind::Phys, m2::Scope::Chunk, c.tag, 6);
            CHECK(info && !m2::LayoutProblem(*info, c.data));
            ++seen;
        }
        CHECK(seen == 7);
        CHECK(m2::LayoutProblem(*row("BDY4", 6), std::vector<uint8_t>(0x31)) != nullptr);
        CHECK(m2::LayoutProblem(*row("SHOJ", 6), std::vector<uint8_t>(0x7C)) != nullptr); // a SHJ2 record is not SHOJ's
    }

    void AdtTables()
    {
        CHECK(adt::kRootChunks.size() == 16 && adt::kTex0Chunks.size() == 12 && adt::kObj0Chunks.size() == 13);
        CHECK(adt::kObj1Chunks.size() == 17 && adt::kLodChunks.size() == 16 && adt::kWdtChunks.size() == 8);
        CHECK(adt::kWdlChunks.size() == 22 && adt::kWdtOccV18Chunks.size() == 3 && adt::kWdtLgtV18Chunks.size() == 1);
        CHECK(adt::kWdtLgtV20Chunks.size() == 5 && adt::kWdtFogsV2Chunks.size() == 4 && adt::kWdtMpvV3Chunks.size() == 4);
        CHECK(adt::kWdtPreloadV1Chunks.size() == 3 && adt::kTexV0Chunks.size() == 4 && adt::kTexV1Chunks.size() == 3);
        CHECK(adt::kDatV26Chunks.size() == 15);

        // Every kind has a table in its version, and its rows are its own, without a duplicate.
        const struct
        {
            adt::FileKind kind;
            uint32_t version;
            std::size_t rows;
        } kTables[] = {
            { adt::FileKind::Root, 18, 16 },     { adt::FileKind::Tex0, 18, 12 },   { adt::FileKind::Obj0, 18, 13 },
            { adt::FileKind::Obj1, 18, 17 },     { adt::FileKind::Lod, 18, 16 },    { adt::FileKind::Wdt, 18, 8 },
            { adt::FileKind::Wdl, 18, 22 },      { adt::FileKind::WdtOcc, 18, 3 },  { adt::FileKind::WdtLgt, 18, 1 },
            { adt::FileKind::WdtLgt, 20, 5 },    { adt::FileKind::WdtFogs, 2, 4 },  { adt::FileKind::WdtMpv, 3, 4 },
            { adt::FileKind::WdtPreload, 1, 3 }, { adt::FileKind::Tex, 0, 4 },      { adt::FileKind::Tex, 1, 3 },
            { adt::FileKind::Dat, 26, 15 },
        };
        std::set<std::tuple<adt::FileKind, adt::Scope, uint32_t, uint32_t>> keys;
        bool unique = true, own = true, nonEmpty = true;
        for (const auto& t : kTables)
        {
            CHECK(adt::Table(t.kind, t.version).size() == t.rows);
            for (const adt::ChunkInfo& row : adt::Table(t.kind, t.version))
            {
                unique = keys.insert({ row.kind, row.scope, row.tag, row.version }).second && unique;
                own = own && row.kind == t.kind && row.version == t.version;
                nonEmpty = nonEmpty && row.name && *row.name;
            }
        }
        CHECK(unique && own && nonEmpty);
        CHECK(adt::Table(adt::FileKind::Root, 17).empty() && adt::Table(adt::FileKind::Tex, 2).empty());
        CHECK(adt::Table(adt::FileKind::WdtLgt, 19).empty() && adt::Table(adt::FileKind::Count).empty());

        const auto find = [](adt::FileKind kind, adt::Scope scope, const char (&tag)[5], uint32_t version = adt::kVersion) { return adt::Find(kind, scope, fmt::Tag(tag), version); };
        const adt::ChunkInfo* mcvt = find(adt::FileKind::Root, adt::Scope::Mcnk, "MCVT");
        CHECK(mcvt && mcvt->fixedSize == 580 && !adt::LayoutProblem(*mcvt, 580) && adt::LayoutProblem(*mcvt, 576));
        CHECK(!find(adt::FileKind::Root, adt::Scope::Top, "MCVT") && find(adt::FileKind::Root, adt::Scope::Top, "MCNK"));
        CHECK(find(adt::FileKind::Root, adt::Scope::Mcnk, "MCNR")->fixedSize == 448);
        CHECK(find(adt::FileKind::Root, adt::Scope::Top, "MHDR")->fixedSize == 64 && !find(adt::FileKind::Root, adt::Scope::Top, "MHDR", 17));
        const adt::ChunkInfo* mcse = find(adt::FileKind::Root, adt::Scope::Mcnk, "MCSE");
        CHECK(mcse && mcse->recordSize == 28 && !adt::LayoutProblem(*mcse, 56) && adt::LayoutProblem(*mcse, 30));
        CHECK(find(adt::FileKind::Tex0, adt::Scope::Mcnk, "MCSH")->fixedSize == 512 && find(adt::FileKind::Tex0, adt::Scope::Mcnk, "MCLY")->recordSize == 16);
        CHECK(find(adt::FileKind::Obj0, adt::Scope::Top, "MDDF")->recordSize == 36 && find(adt::FileKind::Obj0, adt::Scope::Top, "MODF")->recordSize == 64);
        CHECK(find(adt::FileKind::Obj0, adt::Scope::Mcnk, "MCRD")->recordSize == 4 && find(adt::FileKind::Obj1, adt::Scope::Top, "MLFD")->fixedSize == 48);
        CHECK(find(adt::FileKind::Lod, adt::Scope::Top, "MLHD")->fixedSize == 28 && find(adt::FileKind::Lod, adt::Scope::Top, "MBNV")->recordSize == 44);
        CHECK(find(adt::FileKind::Wdt, adt::Scope::Top, "MAIN")->fixedSize == 32768 && find(adt::FileKind::Wdt, adt::Scope::Top, "MAID")->fixedSize == 131072);
        CHECK(find(adt::FileKind::Wdt, adt::Scope::Top, "MPHD")->fixedSize == 32 && find(adt::FileKind::Wdl, adt::Scope::Top, "MAOF")->fixedSize == 16384);
        CHECK(find(adt::FileKind::WdtLgt, adt::Scope::Top, "MPL3", 20)->recordSize == 56 && !find(adt::FileKind::WdtLgt, adt::Scope::Top, "MPL3", 18));
        CHECK(find(adt::FileKind::WdtFogs, adt::Scope::Top, "VFOG", 2)->recordSize == 104 && find(adt::FileKind::WdtMpv, adt::Scope::Top, "PVMI", 3)->fixedSize == 4312);
        CHECK(find(adt::FileKind::Tex, adt::Scope::Top, "TXVR", 0)->fixedSize == 4 && find(adt::FileKind::Tex, adt::Scope::Top, "TXFN", 0) && !find(adt::FileKind::Tex, adt::Scope::Top, "TXFN", 1));
        CHECK(find(adt::FileKind::Dat, adt::Scope::Mcnk, "ALYR", 26) && find(adt::FileKind::Dat, adt::Scope::Layer, "AMAP", 26)->fixedSize == 4096);
        CHECK(!find(adt::FileKind::Dat, adt::Scope::Mcnk, "AMAP", 26));
        CHECK(std::strcmp(adt::KindName(adt::FileKind::WdtPreload), "wdt_preload") == 0 && std::strcmp(adt::KindName(adt::FileKind::Count), "?") == 0);

        // A root tile as stored: version, header, a cell with its fixed header and sub-chunks.
        std::vector<uint8_t> cell(adt::kRootCellHeaderSize, 0);
        Put(cell, "MCVT", std::vector<uint8_t>(580));
        Put(cell, "MCNR", std::vector<uint8_t>(448));
        std::vector<uint8_t> tile;
        Put(tile, "MVER", { 18, 0, 0, 0 });
        Put(tile, "MHDR", std::vector<uint8_t>(64));
        Put(tile, "MCNK", cell);
        std::size_t header = 0;
        CHECK(adt::CellTag(adt::FileKind::Root, header) == fmt::Tag("MCNK") && header == 0x80);
        CHECK(adt::CellTag(adt::FileKind::Dat, header) == fmt::Tag("ACNK") && header == 0x40);
        CHECK(adt::CellTag(adt::FileKind::Tex0, header) == fmt::Tag("MCNK") && header == 0);
        CHECK(adt::CellTag(adt::FileKind::Wdt, header) == 0 && header == 0);
        fmt::Chunk found;
        CHECK(fmt::Chunks(tile).Find(adt::CellTag(adt::FileKind::Root, header), found));
        int subs = 0;
        for (const fmt::Chunk& sub : fmt::Inside(found, adt::kRootCellHeaderSize))
        {
            const adt::ChunkInfo* info = adt::Find(adt::FileKind::Root, adt::Scope::Mcnk, sub.tag);
            CHECK(info && !adt::LayoutProblem(*info, sub.Size()));
            ++subs;
        }
        CHECK(subs == 2);
    }

    void AdtNames()
    {
        adt::FileKind kind = adt::FileKind::Wdt;
        CHECK(adt::KindOf("world\\maps\\testmap\\TestMap.wdt", kind) && kind == adt::FileKind::Wdt);
        CHECK(adt::KindOf("testmap.WDL", kind) && kind == adt::FileKind::Wdl);
        CHECK(adt::KindOf("TestMap_32_48.adt", kind) && kind == adt::FileKind::Root);
        CHECK(adt::KindOf("testmap_32_48_tex0.adt", kind) && kind == adt::FileKind::Tex0);
        CHECK(adt::KindOf("testmap_32_48_obj0.adt", kind) && kind == adt::FileKind::Obj0);
        CHECK(adt::KindOf("testmap_32_48_obj1.adt", kind) && kind == adt::FileKind::Obj1);
        CHECK(adt::KindOf("testmap_32_48_LOD.adt", kind) && kind == adt::FileKind::Lod);
        CHECK(adt::KindOf("testmap_occ.wdt", kind) && kind == adt::FileKind::WdtOcc);
        CHECK(adt::KindOf("testmap_lgt.wdt", kind) && kind == adt::FileKind::WdtLgt);
        CHECK(adt::KindOf("testmap_fogs.wdt", kind) && kind == adt::FileKind::WdtFogs);
        CHECK(adt::KindOf("testmap_mpv.wdt", kind) && kind == adt::FileKind::WdtMpv);
        CHECK(adt::KindOf("testmap_preload.wdt", kind) && kind == adt::FileKind::WdtPreload);
        CHECK(adt::KindOf("testmap_32_48.tex", kind) && kind == adt::FileKind::Tex);
        CHECK(adt::KindOf("testmap_32_48.dat", kind) && kind == adt::FileKind::Dat);
        CHECK(!adt::KindOf("testmap_32_48_tex1.adt", kind) && !adt::KindOf("testmap.blp", kind) && !adt::KindOf("", kind));

        std::vector<uint8_t> lod;
        Put(lod, "MVER", { 18, 0, 0, 0 });
        Put(lod, "MLHD", std::vector<uint8_t>(28));
        std::vector<uint8_t> root;
        Put(root, "MVER", { 18, 0, 0, 0 });
        Put(root, "MHDR", std::vector<uint8_t>(64));
        CHECK(adt::Sniff(adt::FileKind::Root, lod) == adt::FileKind::Lod); // a distance terrain under a root's name
        CHECK(adt::Sniff(adt::FileKind::Root, root) == adt::FileKind::Root);
        CHECK(adt::Sniff(adt::FileKind::Tex0, lod) == adt::FileKind::Tex0); // only a root's name is questioned
        CHECK(adt::Sniff(adt::FileKind::Root, {}) == adt::FileKind::Root);
    }

    namespace drawtag = wxl::m2::drawtag;
    namespace recipe = wxl::m2::skinsheet;

    static_assert(drawtag::kTagMark == 0xA5000000u && drawtag::kTagMask == 0xFF000000u && drawtag::kLevelIndexShift == 16);
    static_assert(drawtag::Pack(2, 1, 0x123, true, 5) == (0xA5000000u | 0x123u << 12 | 1u << 10 | 1u << 8 | 5u << 2 | 2u));
    static_assert(drawtag::IsTag(drawtag::Pack(0, 0, 0, false, 0)) && !drawtag::IsTag(0) && !drawtag::IsTag(0xA4FFFFFFu));
    static_assert(drawtag::LevelIndex(7, 3) == 0x30007u && drawtag::LevelOfIndex(0x30007u) == 3);
    static_assert(recipe::kRecipeMagic == 0x534B4E31u && recipe::kRecipePitchMask == 0x53000000u);
    static_assert(sizeof(recipe::RecipeHeader) == 12 && sizeof(recipe::LayerHeader) == 16);
    static_assert(recipe::LayerSize(5, 100) == 121);

    void DrawTag()
    {
        // The fields round-trip, each in its own bits.
        const uint32_t tag = drawtag::Pack(3, 2, 4095, true, 63);
        CHECK(drawtag::IsTag(tag) && drawtag::Level(tag) == 3 && drawtag::Role(tag) == 2 && drawtag::Mirrored(tag));
        CHECK(drawtag::Mix(tag) == 4095 && drawtag::Gone(tag) == 63);
        const uint32_t plain = drawtag::Pack(1, drawtag::kRoleNone, 0, false, 0);
        CHECK(drawtag::Level(plain) == 1 && drawtag::Role(plain) == 0 && !drawtag::Mirrored(plain) && drawtag::Mix(plain) == 0);
        CHECK(drawtag::Pack(7, 7, 0x1FFF, false, 0xFF) == drawtag::Pack(3, 3, 0xFFF, false, 63)); // cut to their bits
        CHECK((drawtag::Pack(0, 0, 0, false, 0) & ~drawtag::kTagMask) == 0 && (tag & drawtag::kTagMask) == drawtag::kTagMark);

        // The fractions: a share and an alpha in steps, nearest, held within 0 and 1.
        CHECK(drawtag::MixSteps(0.0f) == 0 && drawtag::MixSteps(1.0f) == 4095 && drawtag::MixSteps(2.0f) == 4095);
        CHECK(drawtag::MixSteps(-1.0f) == 0 && drawtag::MixSteps(0.5f) == 2048);
        CHECK(drawtag::GoneSteps(1.0f) == 0 && drawtag::GoneSteps(0.0f) == 63 && drawtag::GoneSteps(3.0f) == 0);
        const uint32_t half = drawtag::Pack(1, 1, drawtag::MixSteps(0.25f), false, drawtag::GoneSteps(0.5f));
        CHECK(std::fabs(drawtag::MixShare(half) - 0.25f) < 1.0f / 4095.0f && std::fabs(drawtag::Alpha(half) - 0.5f) < 1.0f / 63.0f);
        CHECK(drawtag::Alpha(drawtag::Pack(0, 0, 0, false, 0)) == 1.0f);
    }

    void SkinSheetRecipe()
    {
        // A recipe of two layers as the framing says: the header, then each layer's header, path and inline bytes.
        std::vector<uint8_t> bytes(sizeof(recipe::RecipeHeader));
        recipe::RecipeHeader header{};
        header.magic = recipe::kRecipeMagic, header.width = 512, header.height = 512, header.layerCount = 2;
        header.flags = recipe::kFlagRetailOverlay;
        std::memcpy(bytes.data(), &header, sizeof header);
        const char path[] = "base.blp";
        for (const uint32_t inlineLength : { 0u, 4u })
        {
            recipe::LayerHeader layer{};
            layer.kind = 1, layer.blend = 2, layer.x = 8, layer.y = 16, layer.w = 64, layer.h = 32;
            layer.pathLength = inlineLength ? 0 : static_cast<uint16_t>(sizeof path - 1), layer.inlineLength = inlineLength;
            const std::size_t at = bytes.size();
            bytes.resize(at + recipe::LayerSize(layer.pathLength, layer.inlineLength));
            std::memcpy(bytes.data() + at, &layer, sizeof layer);
            if (layer.pathLength)
                std::memcpy(bytes.data() + at + sizeof layer, path, layer.pathLength);
        }
        CHECK(bytes.size() == 12 + 16 + 8 + 16 + 4);

        // Read back: the magic's bytes, the counts at their offsets, the layers by their lengths.
        CHECK(bytes[0] == '1' && bytes[1] == 'N' && bytes[2] == 'K' && bytes[3] == 'S');
        uint16_t width = 0, layers = 0, flags = 0;
        std::memcpy(&width, bytes.data() + 4, 2);
        std::memcpy(&layers, bytes.data() + 8, 2);
        std::memcpy(&flags, bytes.data() + 10, 2);
        CHECK(width == 512 && layers == 2 && flags == recipe::kFlagRetailOverlay);
        std::size_t at = sizeof(recipe::RecipeHeader);
        for (uint16_t i = 0; i < layers; ++i)
        {
            recipe::LayerHeader layer;
            std::memcpy(&layer, bytes.data() + at, sizeof layer);
            CHECK(layer.w == 64 && layer.pathLength == (i == 0 ? 8 : 0) && layer.inlineLength == (i == 0 ? 0u : 4u));
            at += recipe::LayerSize(layer.pathLength, layer.inlineLength);
        }
        CHECK(at == bytes.size());
    }
}

int ModelAndTerrainFormats()
{
    g_failures = 0;
    M2Tables();
    M2Files();
    M2PhysFile();
    AdtTables();
    AdtNames();
    DrawTag();
    SkinSheetRecipe();
    return g_failures;
}
