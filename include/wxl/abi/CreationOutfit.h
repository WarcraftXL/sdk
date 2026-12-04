// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.creation-outfit service: which retail outfit the character creation screen's new character wears, as the
// retail client's C_CharacterCreation.SetSelectedPreviewGearType(Enum.NewCharGear) chooses it. The retail screen asks
// for the preview outfit while the race and class are chosen and for the start outfit in the customization. The
// wxl-modern-m2 extension publishes it and dresses the character with the retail items of CharacterLoadout: purpose 1
// for the preview, 9 for the start (its setting RetailCreationOutfit: 0 keeps CharStartOutfit and refuses the mode).

#ifndef WXL_CREATION_OUTFIT_API_H
#define WXL_CREATION_OUTFIT_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_CREATION_OUTFIT_API_NAME    "wxl.creation-outfit"
#define WXL_CREATION_OUTFIT_API_VERSION 1

/// The outfit kinds, the values of the retail client's Enum.NewCharGear.
#define WXL_NEW_CHAR_GEAR_START   0
#define WXL_NEW_CHAR_GEAR_PREVIEW 1

typedef struct WXL_CreationOutfitApi
{
    uint32_t structSize; ///< members are only ever appended: check it before using a newer one
    uint32_t apiVersion;

    /// The outfit a new character wears on the creation screen (WXL_NEW_CHAR_GEAR_*); a character shown dressed is
    /// dressed again at once when it changes (the creation screen's own dressing, which the other extensions follow).
    /// @return nonzero when taken; 0 for an unknown value, or when the retail outfit is off (logged).
    int(__cdecl* SetPreviewGearType)(uint32_t gear);

    /// The outfit asked last (WXL_NEW_CHAR_GEAR_*).
    uint32_t(__cdecl* GetPreviewGearType)(void);
} WXL_CreationOutfitApi;

#ifdef __cplusplus
}
#endif

#endif // WXL_CREATION_OUTFIT_API_H
