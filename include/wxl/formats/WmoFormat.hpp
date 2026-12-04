// SPDX-License-Identifier: GPL-3.0-or-later
// The map object file (.wmo), version 17: the chunk tables of a root, a group and a distance group, the group header,
// file names and kinds, the sub-chunk index of a group, and the record flags newer files add.

#pragma once

#include "wxl/formats/Chunks.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

/// What a map object file holds, as stored. Tags are the reversed order of Chunks.hpp (Tag("MOHD")); a chunk's data
/// is little endian. Nothing here says what a reader does with a chunk.
namespace wxl::formats::wmo
{
    inline constexpr uint32_t kVersion = 17; // MVER's value in every file the tables describe

    /// The fixed header of a group file's MOGP, before its sub-chunks.
    inline constexpr uint32_t kMogpHeaderSize = 0x44;
    inline constexpr uint32_t kMogpFlags2Offset = 0x3C;      // the header's second flags word
    inline constexpr uint32_t kMogpSplitIndicesOffset = 0x40; // a split child's parent index in its low 16 bits

    /// The files of a map object.
    enum class FileKind : uint8_t
    {
        Root,  ///< name.wmo: materials, groups, portals, doodads, lights, fogs
        Group, ///< name_NNN.wmo: one group's geometry, batches, BSP, liquid
        Lod,   ///< name_NNN_lodN.wmo: a group's distance geometry, with a group's chunks
        Count,
    };

    /// A chunk at the top of its file, or inside a group file's MOGP after its header.
    enum class Scope : uint8_t
    {
        Top,
        Mogp,
    };

    /// One chunk id of one file kind and version: where it lives and the layout of its data.
    struct ChunkInfo
    {
        FileKind kind;
        Scope scope;
        uint32_t tag;
        uint32_t version;
        uint32_t recordSize; ///< the data is whole records of this size (0: no records)
        uint32_t fixedSize;  ///< the data is exactly this size (0: any)
        const char* name;    ///< a descriptive name of the chunk, as reports show it
    };

    namespace tables
    {
        constexpr ChunkInfo RootRow(const char (&tag)[5], uint32_t recordSize, uint32_t fixedSize, const char* name)
        {
            return {FileKind::Root, Scope::Top, Tag(tag), kVersion, recordSize, fixedSize, name};
        }

        constexpr ChunkInfo GroupRow(Scope scope, const char (&tag)[5], uint32_t recordSize, uint32_t fixedSize,
                                     const char* name)
        {
            return {FileKind::Group, scope, Tag(tag), kVersion, recordSize, fixedSize, name};
        }

        template <size_t N>
        constexpr std::array<ChunkInfo, N> WithKind(std::array<ChunkInfo, N> rows, FileKind kind)
        {
            for (ChunkInfo& row : rows)
                row.kind = kind;
            return rows;
        }
    }

    /// The chunks of a root file.
    inline constexpr std::array kRootChunks{
        tables::RootRow("MVER", 0, 4, "Version"),
        tables::RootRow("MOHD", 0, 64, "Header"),
        tables::RootRow("MOTX", 0, 0, "TextureNames"),
        tables::RootRow("MOMT", 64, 0, "Materials"),
        tables::RootRow("MOGN", 0, 0, "GroupNames"),
        tables::RootRow("MOGI", 32, 0, "GroupInfo"),
        tables::RootRow("MOSB", 0, 0, "SkyboxName"),
        tables::RootRow("MOSI", 0, 4, "SkyboxFileDataId"),
        tables::RootRow("MOPV", 12, 0, "PortalVertices"),
        tables::RootRow("MOPT", 20, 0, "Portals"),
        tables::RootRow("MOPR", 8, 0, "PortalRefs"),
        tables::RootRow("MOVV", 12, 0, "VisibleBlockVertices"),
        tables::RootRow("MOVB", 4, 0, "VisibleBlocks"),
        tables::RootRow("MOLT", 48, 0, "Lights"),
        tables::RootRow("MODS", 32, 0, "DoodadSets"),
        tables::RootRow("MODN", 0, 0, "DoodadNames"),
        tables::RootRow("MODI", 4, 0, "DoodadFileDataIds"),
        tables::RootRow("MODD", 40, 0, "DoodadDefs"),
        tables::RootRow("MFOG", 48, 0, "Fogs"),
        tables::RootRow("MCVP", 16, 0, "ConvexVolumePlanes"),
        tables::RootRow("GFID", 4, 0, "GroupFileDataIds"),
        tables::RootRow("MDDI", 4, 0, "DoodadColorScales"),
        tables::RootRow("MAVG", 48, 0, "GlobalAmbientVolumes"),
        tables::RootRow("MAVD", 48, 0, "AmbientVolumes"),
        tables::RootRow("MBVD", 128, 0, "AmbientBoxVolumes"),
        tables::RootRow("MPVD", 4272, 0, "ParticulateVolumes"),
        tables::RootRow("MFED", 16, 0, "FogExtras"),
        tables::RootRow("MGI2", 8, 0, "GroupInfoLods"),
        tables::RootRow("MNLD", 184, 0, "NewLights"),
        tables::RootRow("MDDL", 0, 0, "DetailDoodadLayers"),
        tables::RootRow("MOMX", 16, 0, "MaterialExtras"),
        tables::RootRow("MOUV", 16, 0, "UvAnimations"),
        tables::RootRow("MOLV", 100, 0, "LightExtras"),
        tables::RootRow("MOPE", 16, 0, "PortalExtras"),
        tables::RootRow("MFOB", 0, 0, "FogObjects"),
    };

    /// The chunks of a group file: MVER and MOGP at the top, the rest inside MOGP after its header.
    inline constexpr std::array kGroupChunks{
        tables::GroupRow(Scope::Top, "MVER", 0, 4, "Version"),
        tables::GroupRow(Scope::Top, "MOGP", 0, 0, "GroupHeader"),
        tables::GroupRow(Scope::Mogp, "MOPY", 2, 0, "Polys"),
        tables::GroupRow(Scope::Mogp, "MPY2", 4, 0, "WidePolys"),
        tables::GroupRow(Scope::Mogp, "MOGX", 0, 256, "QueryFaceStarts"),
        tables::GroupRow(Scope::Mogp, "MOQG", 4, 0, "QueryFaceGroundTypes"),
        tables::GroupRow(Scope::Mogp, "MOVI", 2, 0, "Indices"),
        tables::GroupRow(Scope::Mogp, "MOVX", 4, 0, "WideIndices"),
        tables::GroupRow(Scope::Mogp, "MOVT", 12, 0, "Vertices"),
        tables::GroupRow(Scope::Mogp, "MONR", 12, 0, "Normals"),
        tables::GroupRow(Scope::Mogp, "MOTV", 8, 0, "TexCoords"),
        tables::GroupRow(Scope::Mogp, "MOBA", 24, 0, "Batches"),
        tables::GroupRow(Scope::Mogp, "MOLR", 2, 0, "LightRefs"),
        tables::GroupRow(Scope::Mogp, "MODR", 2, 0, "DoodadRefs"),
        tables::GroupRow(Scope::Mogp, "MOBN", 16, 0, "BspNodes"),
        tables::GroupRow(Scope::Mogp, "MOBR", 2, 0, "BspFaces"),
        tables::GroupRow(Scope::Mogp, "MOCV", 4, 0, "VertexColors"),
        tables::GroupRow(Scope::Mogp, "MLIQ", 0, 0, "Liquid"),
        tables::GroupRow(Scope::Mogp, "MOC2", 4, 0, "LayerColors"),
        tables::GroupRow(Scope::Mogp, "MOBS", 24, 0, "ShadowBatches"),
        tables::GroupRow(Scope::Mogp, "MOPB", 24, 0, "PrepassBatches"),
        tables::GroupRow(Scope::Mogp, "MDAL", 0, 4, "AmbientColor"),
        tables::GroupRow(Scope::Mogp, "MNLR", 2, 0, "NewLightRefs"),
        tables::GroupRow(Scope::Mogp, "MOLP", 44, 0, "PointLights"),
        tables::GroupRow(Scope::Mogp, "MOP2", 96, 0, "PointLights2"),
        tables::GroupRow(Scope::Mogp, "MOLS", 56, 0, "SpotLights"),
        tables::GroupRow(Scope::Mogp, "MLSP", 8, 0, "PointLightSets"),
        tables::GroupRow(Scope::Mogp, "MLSS", 8, 0, "SpotLightSets"),
        tables::GroupRow(Scope::Mogp, "MLSK", 40, 0, "LightSetKeys"),
        tables::GroupRow(Scope::Mogp, "MOPL", 16, 0, "TerrainCuttingPlanes"),
        tables::GroupRow(Scope::Mogp, "MOTA", 2, 0, "Tangents"),
        tables::GroupRow(Scope::Mogp, "MAVR", 2, 0, "AmbientVolumeRefs"),
        tables::GroupRow(Scope::Mogp, "MBVR", 2, 0, "BoxVolumeRefs"),
        tables::GroupRow(Scope::Mogp, "MFVR", 2, 0, "FogVolumeRefs"),
        tables::GroupRow(Scope::Mogp, "MPVR", 2, 0, "ParticulateVolumeRefs"),
    };

    /// The chunks of a distance group: the same as a group's.
    inline constexpr std::array kLodChunks = tables::WithKind(kGroupChunks, FileKind::Lod);

    /// The chunk table of a file kind in a version; empty for a kind or a version the tables do not hold.
    inline std::span<const ChunkInfo> Table(FileKind kind, uint32_t version = kVersion)
    {
        if (version != kVersion)
            return {};
        switch (kind)
        {
        case FileKind::Root:
            return kRootChunks;
        case FileKind::Group:
            return kGroupChunks;
        case FileKind::Lod:
            return kLodChunks;
        default:
            return {};
        }
    }

    /// The row of a chunk id in a file kind, scope and version, or null (the tables hold no such chunk).
    inline const ChunkInfo* Find(FileKind kind, Scope scope, uint32_t tag, uint32_t version = kVersion)
    {
        for (const ChunkInfo& row : Table(kind, version))
            if (row.scope == scope && row.tag == tag)
                return &row;
        return nullptr;
    }

    /// Why a chunk of `size` bytes does not match its row's layout, or null.
    inline const char* LayoutProblem(const ChunkInfo& info, size_t size)
    {
        if (info.fixedSize && size != info.fixedSize)
            return "size is not the fixed size";
        if (info.recordSize && size % info.recordSize != 0)
            return "size is not whole records";
        return nullptr;
    }

    /// The kind's name as reports show it ("root", "group", "lod"; "?" for Count).
    inline const char* KindName(FileKind kind)
    {
        static constexpr const char* kNames[] = {"root", "group", "lod"};
        return kind < FileKind::Count ? kNames[static_cast<size_t>(kind)] : "?";
    }

    /// The kind a file name gives, in any letter case: name_NNN_lodN.wmo a distance group (one digit for N), name_NNN.wmo
    /// a group (three digits for NNN), another .wmo a root; false for another file.
    inline bool KindOf(std::string_view name, FileKind& kind)
    {
        const auto digit = [](char c) { return c >= '0' && c <= '9'; };
        const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; };
        const auto digits = [&](size_t at, size_t count) {
            for (size_t i = 0; i < count; ++i)
                if (!digit(name[at + i]))
                    return false;
            return true;
        };
        const auto ends = [&](size_t at, std::string_view text) {
            for (size_t i = 0; i < text.size(); ++i)
                if (lower(name[at + i]) != text[i])
                    return false;
            return true;
        };
        size_t n = name.size();
        if (n < 4 || !ends(n - 4, ".wmo"))
            return false;
        n -= 4;
        if (n >= 9 && ends(n - 5, "_lod") && digit(name[n - 1]) && name[n - 9] == '_' && digits(n - 8, 3))
            return kind = FileKind::Lod, true;
        if (n >= 4 && name[n - 4] == '_' && digits(n - 3, 3))
            return kind = FileKind::Group, true;
        return kind = FileKind::Root, true;
    }

    /// The name of a root's group file: name_NNN.wmo, or name_NNN_lodN.wmo for a distance group (`lod` 1 to 9; 0: the
    /// group itself). `root` is the root's name with or without its .wmo; NNN has at least three digits.
    inline std::string GroupFileName(std::string_view root, uint32_t group, uint32_t lod = 0)
    {
        const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; };
        const std::string_view extension = ".wmo";
        if (root.size() >= extension.size())
        {
            bool match = true;
            for (size_t i = 0; i < extension.size(); ++i)
                match = match && lower(root[root.size() - extension.size() + i]) == extension[i];
            if (match)
                root.remove_suffix(extension.size());
        }
        std::string out(root);
        const std::string number = std::to_string(group);
        out += '_';
        out.append(number.size() < 3 ? 3 - number.size() : 0, '0');
        out += number;
        if (lod)
            out += "_lod" + std::to_string(lod);
        out += ".wmo";
        return out;
    }

    /// The kind a file's chunks say it is: the chunk after MVER is MOHD in a root, MOGP in a group (a named distance
    /// group stays one). The named kind when the file says neither (empty, or cut short).
    inline FileKind Sniff(FileKind named, std::span<const uint8_t> bytes)
    {
        int index = 0;
        for (const Chunk& chunk : Chunks(bytes))
        {
            if (index++ != 1)
                continue;
            if (chunk.tag == Tag("MOHD"))
                return FileKind::Root;
            if (chunk.tag == Tag("MOGP"))
                return named == FileKind::Lod ? FileKind::Lod : FileKind::Group;
            break;
        }
        return named;
    }

    /// A group file's MOGP data after its header (the sub-chunks), or false (no MOGP, or one shorter than its header).
    inline bool MogpBody(std::span<const uint8_t> file, std::span<const uint8_t>& body)
    {
        for (const Chunk& chunk : Chunks(file))
        {
            if (chunk.tag != Tag("MOGP"))
                continue;
            if (chunk.Size() < kMogpHeaderSize)
                return false;
            body = chunk.data.subspan(kMogpHeaderSize);
            return true;
        }
        return false;
    }

    /// One sub-chunk: its data in the buffer indexed (null when the group has none) and its size.
    struct SubChunk
    {
        const uint8_t* data = nullptr;
        uint32_t size = 0;
        explicit operator bool() const { return data != nullptr; }
    };

    /// The sub-chunks of a group by tag. The texture coordinate sets (4 at most) and the vertex colour sets (2 at most)
    /// keep their first occurrences in file order; any other tag keeps its last.
    struct GroupIndex
    {
        SubChunk mopy, mpy2, movi, movx, movt, monr, moba, molr, modr, mobn, mobr, mliq, mori, morb, mogx, moqg, moc2;
        SubChunk motv[4];
        uint32_t motvCount = 0;
        SubChunk mocv[2];
        uint32_t mocvCount = 0;
        bool cut = false; ///< a sub-chunk runs past the data: the sub-chunks before it only
    };

    /// Indexes the sub-chunks of a group's MOGP data after its header (MogpBody).
    inline GroupIndex IndexGroup(std::span<const uint8_t> body)
    {
        GroupIndex out;
        const Chunks inside(body);
        for (const Chunk& chunk : inside)
        {
            const SubChunk slot{chunk.data.data(), chunk.Size()};
            switch (chunk.tag)
            {
            case Tag("MOPY"): out.mopy = slot; break;
            case Tag("MPY2"): out.mpy2 = slot; break;
            case Tag("MOVI"): out.movi = slot; break;
            case Tag("MOVX"): out.movx = slot; break;
            case Tag("MOVT"): out.movt = slot; break;
            case Tag("MONR"): out.monr = slot; break;
            case Tag("MOBA"): out.moba = slot; break;
            case Tag("MOLR"): out.molr = slot; break;
            case Tag("MODR"): out.modr = slot; break;
            case Tag("MOBN"): out.mobn = slot; break;
            case Tag("MOBR"): out.mobr = slot; break;
            case Tag("MLIQ"): out.mliq = slot; break;
            case Tag("MORI"): out.mori = slot; break;
            case Tag("MORB"): out.morb = slot; break;
            case Tag("MOGX"): out.mogx = slot; break;
            case Tag("MOQG"): out.moqg = slot; break;
            case Tag("MOC2"): out.moc2 = slot; break;
            case Tag("MOTV"):
                if (out.motvCount < 4)
                    out.motv[out.motvCount++] = slot;
                break;
            case Tag("MOCV"):
                if (out.mocvCount < 2)
                    out.mocv[out.mocvCount++] = slot;
                break;
            default:
                break;
            }
        }
        out.cut = inside.Error() != ChunkError::None;
        return out;
    }

    // Record flags and sizes newer files add to the layouts above.

    /// MOBA flag: the batch's material is the u16 at record offset 0x0A (where older files end a box coordinate) and
    /// the batch ships no box; the older files keep the material in the byte after the flags.
    inline constexpr uint8_t kBatchFlagWideMaterial = 0x2;

    /// A MOPY face record (flags byte, material byte) and an MPY2 one (flags u16, material u16).
    inline constexpr uint32_t kPolySize = 2, kWidePolySize = 4;

    /// The material a face without one holds: MOPY's byte, MPY2's u16.
    inline constexpr uint32_t kPolyNoMaterial = 0xFF, kWidePolyNoMaterial = 0xFFFF;

    /// MPY2 flag: the face's ground type is MOQG's, at the face's index past MOGX's first face.
    inline constexpr uint32_t kWidePolyFlagQueryGroundType = 0x100;

    /// MOGP flags2 (kMogpFlags2Offset): a split group parent, and a split group child (kMogpSplitIndicesOffset holds its
    /// parent's index). A split family is one room cut in pieces; the children carry no portal.
    inline constexpr uint32_t kGroupFlags2SplitParent = 0x40, kGroupFlags2SplitChild = 0x80;
}
