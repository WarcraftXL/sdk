// SPDX-License-Identifier: GPL-3.0-or-later
// The terrain files: the map (.wdt), its low-detail map (.wdl), a tile's root, texture, object, far object and distance
// terrain files (.adt), the map's extra files (_occ, _lgt, _fogs, _mpv, _preload .wdt, .tex) and the editor's tile
// (.dat): their chunk tables by version, record sizes, fixed headers and file kinds.

#pragma once

#include "wxl/formats/Chunks.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

/// What a terrain file holds, as stored. Tags are the reversed order of Chunks.hpp (Tag("MCNK")); a chunk's data is
/// little endian. A file's version is its MVER chunk's value (its TXVR chunk's for a .tex). Nothing here says what a
/// reader does with a chunk.
namespace wxl::formats::adt
{
    /// MVER's value in the tile, map and low-detail map files the tables describe.
    inline constexpr uint32_t kVersion = 18;

    /// The versions of the map's extra files: _lgt.wdt 18 (a version chunk only) and 20, _occ.wdt 18, _fogs.wdt 2,
    /// _mpv.wdt 3, _preload.wdt 1, .tex 0 and 1, .dat 26.
    inline constexpr uint32_t kLgtVersionEmpty = 18, kLgtVersion = 20, kOccVersion = 18, kFogsVersion = 2;
    inline constexpr uint32_t kMpvVersion = 3, kPreloadVersion = 1, kTexVersionFirst = 0, kTexVersion = 1, kDatVersion = 26;

    /// The cells of a tile: every tile file that has them holds 256 cell chunks, one per terrain chunk.
    inline constexpr uint32_t kCellsPerTile = 256;

    /// The fixed headers of a root file's cell chunk (MCNK), of an editor tile's cell (ACNK) and of a cell's layer
    /// (ALYR); the sub-chunks follow them.
    inline constexpr size_t kRootCellHeaderSize = 0x80;
    inline constexpr size_t kEditorCellHeaderSize = 0x40;
    inline constexpr size_t kEditorLayerHeaderSize = 0x20;

    /// The files of a map and of a tile.
    enum class FileKind : uint8_t
    {
        Wdt,        ///< name.wdt: the map's header, tile flags and file ids
        Wdl,        ///< name.wdl: the map's low-detail heights
        Root,       ///< name_x_y.adt: a tile's terrain cells, liquids and flight bounds
        Tex0,       ///< name_x_y_tex0.adt: a tile's textures and alpha maps
        Obj0,       ///< name_x_y_obj0.adt: a tile's model and map object placements
        Obj1,       ///< name_x_y_obj1.adt: a tile's far model and map object placements
        Lod,        ///< name_x_y_lod.adt: a tile's distance terrain
        WdtOcc,     ///< name_occ.wdt: terrain occluders per tile
        WdtLgt,     ///< name_lgt.wdt: point and spot lights
        WdtFogs,    ///< name_fogs.wdt: fog volumes
        WdtMpv,     ///< name_mpv.wdt: particulate volumes
        WdtPreload, ///< name_preload.wdt: files to load with the map
        Tex,        ///< .tex: the map's low-resolution textures
        Dat,        ///< .dat: a tile as the world editor keeps it
        Count,
    };

    /// A chunk at the top of its file, inside one of the file's cells (MCNK, a .dat's ACNK), or inside a .dat cell's
    /// layer (ALYR).
    enum class Scope : uint8_t
    {
        Top,
        Mcnk,
        Layer,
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
        /// Builds the rows of one file kind and version.
        struct Maker
        {
            FileKind kind;
            uint32_t version;

            constexpr ChunkInfo In(Scope scope, const char (&tag)[5], uint32_t recordSize, uint32_t fixedSize,
                                   const char* name) const
            {
                return {kind, scope, Tag(tag), version, recordSize, fixedSize, name};
            }

            constexpr ChunkInfo Top(const char (&tag)[5], uint32_t recordSize, uint32_t fixedSize, const char* name) const
            {
                return In(Scope::Top, tag, recordSize, fixedSize, name);
            }
        };

        inline constexpr Maker root{FileKind::Root, kVersion};
        inline constexpr Maker tex0{FileKind::Tex0, kVersion};
        inline constexpr Maker obj0{FileKind::Obj0, kVersion};
        inline constexpr Maker obj1{FileKind::Obj1, kVersion};
        inline constexpr Maker lod{FileKind::Lod, kVersion};
        inline constexpr Maker wdt{FileKind::Wdt, kVersion};
        inline constexpr Maker wdl{FileKind::Wdl, kVersion};
        inline constexpr Maker occ{FileKind::WdtOcc, kOccVersion};
        inline constexpr Maker lgt18{FileKind::WdtLgt, kLgtVersionEmpty};
        inline constexpr Maker lgt{FileKind::WdtLgt, kLgtVersion};
        inline constexpr Maker fogs{FileKind::WdtFogs, kFogsVersion};
        inline constexpr Maker mpv{FileKind::WdtMpv, kMpvVersion};
        inline constexpr Maker preload{FileKind::WdtPreload, kPreloadVersion};
        inline constexpr Maker tex{FileKind::Tex, kTexVersion};
        inline constexpr Maker tex0v{FileKind::Tex, kTexVersionFirst};
        inline constexpr Maker dat{FileKind::Dat, kDatVersion};
    }

    /// The chunks of a root tile file (name_x_y.adt), with the blend meshes newer files add.
    inline constexpr std::array kRootChunks{
        tables::root.Top("MVER", 0, 4, "Version"),
        tables::root.Top("MHDR", 0, 64, "AreaHeader"),
        tables::root.Top("MCNK", 0, 0, "MapChunk"),
        tables::root.Top("MFBO", 0, 36, "FlightBounds"),
        tables::root.Top("MH2O", 0, 0, "Liquids"),
        tables::root.Top("MBMH", 28, 0, "BlendMeshHeaders"),
        tables::root.Top("MBBB", 28, 0, "BlendMeshBounds"),
        tables::root.Top("MBMI", 2, 0, "BlendMeshIndices"),
        tables::root.Top("MBNV", 44, 0, "BlendMeshVertices"),
        tables::root.In(Scope::Mcnk, "MCVT", 0, 580, "Heights"),
        tables::root.In(Scope::Mcnk, "MCNR", 0, 448, "Normals"),
        tables::root.In(Scope::Mcnk, "MCSE", 28, 0, "SoundEmitters"),
        tables::root.In(Scope::Mcnk, "MCCV", 0, 580, "VertexColors"),
        tables::root.In(Scope::Mcnk, "MCLV", 0, 580, "VertexLighting"),
        tables::root.In(Scope::Mcnk, "MPTX", 16, 0, "PredominantLayerHighBits"),
        tables::root.In(Scope::Mcnk, "MCBB", 20, 0, "BlendBatches"),
    };

    /// The chunks of a texture tile file (_tex0.adt).
    inline constexpr std::array kTex0Chunks{
        tables::tex0.Top("MVER", 0, 4, "Version"),
        tables::tex0.Top("MAMP", 0, 4, "AlphaMapScale"),
        tables::tex0.Top("MCNK", 0, 0, "MapChunk"),
        tables::tex0.Top("MDID", 4, 0, "DiffuseTextureIds"),
        tables::tex0.Top("MHID", 4, 0, "HeightTextureIds"),
        tables::tex0.Top("MTXP", 16, 0, "TextureParams"),
        tables::tex0.Top("MTEX", 0, 0, "TextureNames"),
        tables::tex0.Top("MTCG", 16, 0, "TextureColorGrading"),
        tables::tex0.In(Scope::Mcnk, "MCLY", 16, 0, "Layers"),
        tables::tex0.In(Scope::Mcnk, "MCAL", 0, 0, "AlphaMaps"),
        tables::tex0.In(Scope::Mcnk, "MCSH", 0, 512, "ShadowMap"),
        tables::tex0.In(Scope::Mcnk, "MCMT", 0, 4, "TerrainMaterials"),
    };

    /// The chunks of an object tile file (_obj0.adt).
    inline constexpr std::array kObj0Chunks{
        tables::obj0.Top("MVER", 0, 4, "Version"),
        tables::obj0.Top("MMDX", 0, 0, "ModelNames"),
        tables::obj0.Top("MMID", 4, 0, "ModelNameOffsets"),
        tables::obj0.Top("MWMO", 0, 0, "MapObjectNames"),
        tables::obj0.Top("MWID", 4, 0, "MapObjectNameOffsets"),
        tables::obj0.Top("MWDR", 8, 0, "DoodadSetRanges"),
        tables::obj0.Top("MWDS", 2, 0, "DoodadSetIds"),
        tables::obj0.Top("MLMB", 1, 0, "MapObjectLodBits"),
        tables::obj0.Top("MDDF", 36, 0, "DoodadPlacements"),
        tables::obj0.Top("MODF", 64, 0, "MapObjectPlacements"),
        tables::obj0.Top("MCNK", 0, 0, "MapChunk"),
        tables::obj0.In(Scope::Mcnk, "MCRD", 4, 0, "DoodadRefs"),
        tables::obj0.In(Scope::Mcnk, "MCRW", 4, 0, "MapObjectRefs"),
    };

    /// The chunks of a far object tile file (_obj1.adt).
    inline constexpr std::array kObj1Chunks{
        tables::obj1.Top("MVER", 0, 4, "Version"),
        tables::obj1.Top("MMDX", 0, 0, "ModelNames"),
        tables::obj1.Top("MMID", 4, 0, "ModelNameOffsets"),
        tables::obj1.Top("MWMO", 0, 0, "MapObjectNames"),
        tables::obj1.Top("MWID", 4, 0, "MapObjectNameOffsets"),
        tables::obj1.Top("MWDR", 8, 0, "DoodadSetRanges"),
        tables::obj1.Top("MWDS", 2, 0, "DoodadSetIds"),
        tables::obj1.Top("MLMB", 1, 0, "MapObjectLodBits"),
        tables::obj1.Top("MLDD", 36, 0, "FarDoodadPlacements"),
        tables::obj1.Top("MLDX", 28, 0, "FarDoodadBounds"),
        tables::obj1.Top("MLMD", 40, 0, "FarMapObjectPlacements"),
        tables::obj1.Top("MLMX", 28, 0, "FarMapObjectBounds"),
        tables::obj1.Top("MLFD", 0, 48, "FarLodOffsets"),
        tables::obj1.Top("MLDL", 4, 0, "FarDoodadDistances"),
        tables::obj1.Top("MLDB", 1, 0, "FarDoodadLodBits"),
        tables::obj1.Top("MDLI", 4, 0, "DestructibleRefs"),
        tables::obj1.Top("MDLD", 32, 0, "Destructibles"),
    };

    /// The chunks of a distance terrain tile file (_lod.adt).
    inline constexpr std::array kLodChunks{
        tables::lod.Top("MVER", 0, 4, "Version"),
        tables::lod.Top("MLHD", 0, 28, "LodHeader"),
        tables::lod.Top("MLVH", 4, 0, "LodHeights"),
        tables::lod.Top("MLLL", 20, 0, "LodLevels"),
        tables::lod.Top("MLND", 24, 0, "LodQuadTree"),
        tables::lod.Top("MLVI", 2, 0, "LodIndices"),
        tables::lod.Top("MLSI", 2, 0, "LodSkirtIndices"),
        tables::lod.Top("MLLD", 0, 0, "LodLiquidMaps"),
        tables::lod.Top("MLLN", 0, 24, "LodLiquidHeader"),
        tables::lod.Top("MLLI", 2, 0, "LodLiquidIndices"),
        tables::lod.Top("MLLV", 12, 0, "LodLiquidVertices"),
        tables::lod.Top("MBMH", 28, 0, "BlendMeshHeaders"),
        tables::lod.Top("MBBB", 28, 0, "BlendMeshBounds"),
        tables::lod.Top("MBMI", 2, 0, "BlendMeshIndices"),
        tables::lod.Top("MBNV", 44, 0, "BlendMeshVertices"),
        tables::lod.Top("MBMB", 20, 0, "BlendMeshBatches"),
    };

    /// The chunks of a map file (.wdt).
    inline constexpr std::array kWdtChunks{
        tables::wdt.Top("MVER", 0, 4, "Version"),
        tables::wdt.Top("MPHD", 0, 32, "MapHeader"),
        tables::wdt.Top("MAIN", 0, 32768, "TileFlags"),
        tables::wdt.Top("MAID", 0, 131072, "TileFileIds"),
        tables::wdt.Top("MAI2", 0, 131072, "TileFileIdsMore"),
        tables::wdt.Top("MWMO", 0, 0, "MapObjectNames"),
        tables::wdt.Top("MODF", 0, 64, "MapObjectPlacements"),
        tables::wdt.Top("MANM", 0, 0, "NavigationMeshes"),
    };

    /// The chunks of a low-detail map file (.wdl).
    inline constexpr std::array kWdlChunks{
        tables::wdl.Top("MVER", 0, 4, "Version"),
        tables::wdl.Top("MAOF", 0, 16384, "LowAreaOffsets"),
        tables::wdl.Top("MARE", 0, 1090, "LowAreaHeights"),
        tables::wdl.Top("MAHO", 0, 32, "LowAreaHoles"),
        tables::wdl.Top("MAOE", 0, 32, "LowAreaOcean"),
        tables::wdl.Top("MLDD", 36, 0, "FarDoodadPlacements"),
        tables::wdl.Top("MLDX", 28, 0, "FarDoodadBounds"),
        tables::wdl.Top("MLMD", 40, 0, "FarMapObjectPlacements"),
        tables::wdl.Top("MLMX", 28, 0, "FarMapObjectBounds"),
        tables::wdl.Top("MLDF", 8, 0, "LowDoodadLods"),
        tables::wdl.Top("MLMB", 1, 0, "MapObjectLodBits"),
        tables::wdl.Top("MLDL", 4, 0, "FarDoodadDistances"),
        tables::wdl.Top("MLDB", 1, 0, "FarDoodadLodBits"),
        tables::wdl.Top("MWMO", 0, 0, "MapObjectNames"),
        tables::wdl.Top("MWID", 4, 0, "MapObjectNameOffsets"),
        tables::wdl.Top("MODF", 64, 0, "MapObjectPlacements"),
        tables::wdl.Top("MSSN", 32, 0, "SkyScenes"),
        tables::wdl.Top("MSSC", 28, 0, "SkySceneColors"),
        tables::wdl.Top("MSSO", 48, 0, "SkySceneObjects"),
        tables::wdl.Top("MSSF", 8, 0, "SkySceneFlags"),
        tables::wdl.Top("MSLD", 32, 0, "SkyLightData"),
        tables::wdl.Top("MSLI", 4, 0, "SkyLightIds"),
    };

    /// The chunks of an occlusion map file (_occ.wdt), version 18.
    inline constexpr std::array kWdtOccV18Chunks{
        tables::occ.Top("MVER", 0, 4, "Version"),
        tables::occ.Top("MAOI", 12, 0, "OcclusionIndex"),
        tables::occ.Top("MAOH", 578, 0, "OcclusionHeights"),
    };

    /// The chunks of a light map file (_lgt.wdt), version 18.
    inline constexpr std::array kWdtLgtV18Chunks{
        tables::lgt18.Top("MVER", 0, 4, "Version"),
    };

    /// The chunks of a light map file (_lgt.wdt), version 20.
    inline constexpr std::array kWdtLgtV20Chunks{
        tables::lgt.Top("MVER", 0, 4, "Version"),
        tables::lgt.Top("MPL3", 56, 0, "PointLights"),
        tables::lgt.Top("MSLT", 64, 0, "SpotLights"),
        tables::lgt.Top("MTEX", 4, 0, "LightTextures"),
        tables::lgt.Top("MLTA", 12, 0, "LightAnimations"),
    };

    /// The chunks of a fog volume file (_fogs.wdt), version 2.
    inline constexpr std::array kWdtFogsV2Chunks{
        tables::fogs.Top("MVER", 0, 4, "Version"),
        tables::fogs.Top("VFOG", 104, 0, "FogVolumes"),
        tables::fogs.Top("VFEX", 0, 96, "FogVolumeExtras"),
        tables::fogs.Top("VFE2", 0, 176, "FogVolumeExtras2"),
    };

    /// The chunks of a particulate volume file (_mpv.wdt), version 3.
    inline constexpr std::array kWdtMpvV3Chunks{
        tables::mpv.Top("MVER", 0, 4, "Version"),
        tables::mpv.Top("PVMI", 0, 4312, "ParticleVolume"),
        tables::mpv.Top("PVPD", 16, 0, "ParticleVolumePlanes"),
        tables::mpv.Top("PVBD", 64, 0, "ParticleVolumeBounds"),
    };

    /// The chunks of a preload list file (_preload.wdt), version 1.
    inline constexpr std::array kWdtPreloadV1Chunks{
        tables::preload.Top("MVER", 0, 4, "Version"),
        tables::preload.Top("MHDR", 0, 4, "PreloadHeader"),
        tables::preload.Top("MMFE", 4, 0, "PreloadFileIds"),
    };

    /// The chunks of a map texture LOD file (.tex), version 0 (its version chunk is TXVR).
    inline constexpr std::array kTexV0Chunks{
        tables::tex0v.Top("TXVR", 0, 4, "Version"),
        tables::tex0v.Top("TXBT", 12, 0, "LowTextureDirectory"),
        tables::tex0v.Top("TXMD", 0, 0, "LowTextureData"),
        tables::tex0v.Top("TXFN", 0, 0, "LowTextureNames"),
    };

    /// The chunks of a map texture LOD file (.tex), version 1.
    inline constexpr std::array kTexV1Chunks{
        tables::tex.Top("TXVR", 0, 4, "Version"),
        tables::tex.Top("TXBT", 12, 0, "LowTextureDirectory"),
        tables::tex.Top("TXMD", 0, 0, "LowTextureData"),
    };

    /// The chunks of an editor tile file (.dat), version 26.
    inline constexpr std::array kDatV26Chunks{
        tables::dat.Top("MVER", 0, 4, "Version"),
        tables::dat.Top("AHDR", 0, 64, "EditorHeader"),
        tables::dat.Top("ALOC", 0, 20, "EditorLocation"),
        tables::dat.Top("AOCH", 0, 2048, "EditorUnknownTable"),
        tables::dat.Top("AVTX", 0, 132100, "EditorHeights"),
        tables::dat.Top("ANRM", 0, 99075, "EditorNormals"),
        tables::dat.Top("ACVT", 0, 132100, "EditorVertexColors"),
        tables::dat.Top("ATEX", 0, 0, "EditorTexturePath"),
        tables::dat.Top("ADOO", 0, 0, "EditorModelPath"),
        tables::dat.Top("ACNK", 0, 0, "EditorChunk"),
        tables::dat.In(Scope::Mcnk, "ALYR", 0, 0, "EditorLayer"),
        tables::dat.In(Scope::Layer, "AMAP", 0, 4096, "EditorAlphaMap"),
        tables::dat.In(Scope::Mcnk, "ACDO", 0, 0, "EditorPlacement"),
        tables::dat.Top("AGRP", 0, 0, "EditorGroup"),
        tables::dat.Top("AFBO", 0, 72, "EditorFlightBounds"),
    };

    /// The table of a file kind in a version; empty for a kind or a version the tables do not hold.
    inline std::span<const ChunkInfo> Table(FileKind kind, uint32_t version = kVersion)
    {
        switch (kind)
        {
        case FileKind::Root: return version == kVersion ? std::span<const ChunkInfo>(kRootChunks) : std::span<const ChunkInfo>();
        case FileKind::Tex0: return version == kVersion ? std::span<const ChunkInfo>(kTex0Chunks) : std::span<const ChunkInfo>();
        case FileKind::Obj0: return version == kVersion ? std::span<const ChunkInfo>(kObj0Chunks) : std::span<const ChunkInfo>();
        case FileKind::Obj1: return version == kVersion ? std::span<const ChunkInfo>(kObj1Chunks) : std::span<const ChunkInfo>();
        case FileKind::Lod: return version == kVersion ? std::span<const ChunkInfo>(kLodChunks) : std::span<const ChunkInfo>();
        case FileKind::Wdt: return version == kVersion ? std::span<const ChunkInfo>(kWdtChunks) : std::span<const ChunkInfo>();
        case FileKind::Wdl: return version == kVersion ? std::span<const ChunkInfo>(kWdlChunks) : std::span<const ChunkInfo>();
        case FileKind::WdtOcc:
            return version == kOccVersion ? std::span<const ChunkInfo>(kWdtOccV18Chunks) : std::span<const ChunkInfo>();
        case FileKind::WdtLgt:
            if (version == kLgtVersionEmpty)
                return kWdtLgtV18Chunks;
            return version == kLgtVersion ? std::span<const ChunkInfo>(kWdtLgtV20Chunks) : std::span<const ChunkInfo>();
        case FileKind::WdtFogs:
            return version == kFogsVersion ? std::span<const ChunkInfo>(kWdtFogsV2Chunks) : std::span<const ChunkInfo>();
        case FileKind::WdtMpv:
            return version == kMpvVersion ? std::span<const ChunkInfo>(kWdtMpvV3Chunks) : std::span<const ChunkInfo>();
        case FileKind::WdtPreload:
            return version == kPreloadVersion ? std::span<const ChunkInfo>(kWdtPreloadV1Chunks) : std::span<const ChunkInfo>();
        case FileKind::Tex:
            if (version == kTexVersionFirst)
                return kTexV0Chunks;
            return version == kTexVersion ? std::span<const ChunkInfo>(kTexV1Chunks) : std::span<const ChunkInfo>();
        case FileKind::Dat: return version == kDatVersion ? std::span<const ChunkInfo>(kDatV26Chunks) : std::span<const ChunkInfo>();
        default: return {};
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

    /// The kind's name as reports show it ("wdt", "wdl", "root", "tex0", "obj0", "obj1", "lod", "wdt_occ", "wdt_lgt",
    /// "wdt_fogs", "wdt_mpv", "wdt_preload", "tex", "dat"; "?" for Count).
    inline const char* KindName(FileKind kind)
    {
        static constexpr const char* kNames[] = {"wdt",     "wdl",         "root",   "tex0", "obj0", "obj1", "lod",
                                                 "wdt_occ", "wdt_lgt",     "wdt_fogs", "wdt_mpv", "wdt_preload", "tex", "dat"};
        return kind < FileKind::Count ? kNames[static_cast<size_t>(kind)] : "?";
    }

    /// The tag of the chunk that holds a file's version: MVER, or TXVR for a .tex.
    constexpr uint32_t VersionTag(FileKind kind) { return kind == FileKind::Tex ? Tag("TXVR") : Tag("MVER"); }

    /// The chunk that holds a file's cells and the size of its fixed header; tag 0 when the kind has no cells. The
    /// sub-chunks of a cell are in Scope::Mcnk; a .dat cell's layers (ALYR, with kEditorLayerHeaderSize) hold Scope::Layer.
    constexpr uint32_t CellTag(FileKind kind, size_t& header)
    {
        header = 0;
        if (kind == FileKind::Root || kind == FileKind::Tex0 || kind == FileKind::Obj0 || kind == FileKind::Obj1)
        {
            header = kind == FileKind::Root ? kRootCellHeaderSize : 0;
            return Tag("MCNK");
        }
        if (kind == FileKind::Dat)
        {
            header = kEditorCellHeaderSize;
            return Tag("ACNK");
        }
        return 0;
    }

    /// The kind a file name gives, in any letter case (name.wdt, name.wdl, name_x_y.adt, name_x_y_tex0.adt, _obj0.adt,
    /// _obj1.adt, _lod.adt, name_occ.wdt, _lgt.wdt, _fogs.wdt, _mpv.wdt, _preload.wdt, x.tex, x.dat); false for another
    /// file, a _tex1.adt included.
    inline bool KindOf(std::string_view name, FileKind& kind)
    {
        const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; };
        const auto ends = [&](std::string_view suffix) {
            if (name.size() < suffix.size())
                return false;
            const size_t at = name.size() - suffix.size();
            for (size_t i = 0; i < suffix.size(); ++i)
                if (lower(name[at + i]) != suffix[i])
                    return false;
            return true;
        };
        // The map's other .wdt files are named first: ".wdt" alone is the map file.
        static constexpr struct
        {
            std::string_view suffix;
            FileKind kind;
        } kSuffixes[] = {{"_tex0.adt", FileKind::Tex0},       {"_obj0.adt", FileKind::Obj0},
                         {"_obj1.adt", FileKind::Obj1},       {"_lod.adt", FileKind::Lod},
                         {"_occ.wdt", FileKind::WdtOcc},      {"_lgt.wdt", FileKind::WdtLgt},
                         {"_fogs.wdt", FileKind::WdtFogs},    {"_mpv.wdt", FileKind::WdtMpv},
                         {"_preload.wdt", FileKind::WdtPreload}, {".wdl", FileKind::Wdl},
                         {".wdt", FileKind::Wdt},             {".tex", FileKind::Tex},
                         {".dat", FileKind::Dat}};
        for (const auto& s : kSuffixes)
            if (ends(s.suffix))
                return kind = s.kind, true;
        if (ends(".adt") && !ends("_tex1.adt"))
            return kind = FileKind::Root, true;
        return false;
    }

    /// The kind a file's chunks say it is: a "root" whose second chunk is the distance terrain header (MLHD) is a
    /// _lod file under a root's name. Otherwise the named kind.
    inline FileKind Sniff(FileKind named, std::span<const uint8_t> bytes)
    {
        if (named != FileKind::Root)
            return named;
        int index = 0;
        for (const Chunk& chunk : Chunks(bytes))
            if (index++ == 1)
                return chunk.tag == Tag("MLHD") ? FileKind::Lod : named;
        return named;
    }
}
