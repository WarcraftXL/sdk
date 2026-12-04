// SPDX-License-Identifier: GPL-3.0-or-later
// The skin-sheet recipe: the bytes the model extension hands to a renderer that composes a character's skin sheet
// itself, in place of the sheet's finished texels. The recipe is a header and a list of layers; each layer names a
// rectangle of the sheet, how it is blended, and a texture by path or by bytes. The value has no service: both sides
// include this header. All integers are little endian and the structures are packed.

#pragma once

#include <cstddef>
#include <cstdint>

/// The recipe: a RecipeHeader, then `layerCount` layers, each a LayerHeader followed by `pathLength` bytes of path (not
/// zero-terminated) and `inlineLength` bytes of inline data. The sheet is width x height texels. Which byte values
/// `kind` and `blend` take, and what the inline data of a kind holds, are the model extension's and the renderer's own
/// (this header gives the framing only).
namespace wxl::m2::skinsheet
{
    /// The recipe starts with this magic ('SKN1'), as a u32: the stored bytes read 1, N, K, S.
    inline constexpr uint32_t kRecipeMagic = 0x534B4E31u;

    /// The value a texture lock's pitch carries to announce a recipe: 'S' << 24. How the renderer compares it with the
    /// pitch is not given here.
    inline constexpr uint32_t kRecipePitchMask = 0x53000000u;

    /// RecipeHeader::flags bit 0: the sheet is composed for the retail overlay.
    inline constexpr uint16_t kFlagRetailOverlay = 0x1;

    /// The longest path a layer holds: its length is a u16 and a longer path is cut.
    inline constexpr uint32_t kMaxPathLength = 0xFFFF;

#pragma pack(push, 1)
    struct RecipeHeader
    {
        uint32_t magic;      // 0x00  kRecipeMagic
        uint16_t width;      // 0x04  the sheet's texels
        uint16_t height;     // 0x06
        uint16_t layerCount; // 0x08
        uint16_t flags;      // 0x0A  kFlag*
    };

    struct LayerHeader
    {
        uint8_t  kind;         // 0x00
        uint8_t  blend;        // 0x01
        uint16_t x;            // 0x02  the layer's rectangle in the sheet, in texels
        uint16_t y;            // 0x04
        uint16_t w;            // 0x06
        uint16_t h;            // 0x08
        uint16_t pathLength;   // 0x0A  bytes of path after this header
        uint32_t inlineLength; // 0x0C  bytes of inline data after the path
    };
#pragma pack(pop)

    static_assert(sizeof(RecipeHeader) == 12, "RecipeHeader");
    static_assert(sizeof(LayerHeader) == 16 && offsetof(LayerHeader, inlineLength) == 0x0C, "LayerHeader");

    /// The bytes of one layer: its header, its path and its inline data.
    constexpr size_t LayerSize(uint16_t pathLength, uint32_t inlineLength)
    {
        return sizeof(LayerHeader) + pathLength + inlineLength;
    }
}
