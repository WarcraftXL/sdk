// SPDX-License-Identifier: GPL-3.0-or-later
// CreationOutfit: the wxl.creation-outfit service in C++.
//
//     Service<CreationOutfit> outfit;
//     if (outfit) outfit->SetPreviewGearType(WXL_NEW_CHAR_GEAR_PREVIEW);

#pragma once

#include "wxl/Service.hpp"
#include "wxl/abi/CreationOutfit.h"

namespace wxl
{
    /// The outfit of the character creation screen's new character, which the wxl-modern-m2 extension publishes.
    /// Absent when it is not installed.
    class CreationOutfit
    {
    public:
        CreationOutfit() = default;
        explicit CreationOutfit(const WXL_CreationOutfitApi* api) : m_api(api) {}

        /// The C table.
        const WXL_CreationOutfitApi* Table() const { return m_api; }

        /// Asks for an outfit (WXL_NEW_CHAR_GEAR_*); false for an unknown value or with the retail outfit off.
        bool SetPreviewGearType(uint32_t gear) const { return m_api->SetPreviewGearType(gear) != 0; }

        /// The outfit asked last (WXL_NEW_CHAR_GEAR_*).
        uint32_t PreviewGearType() const { return m_api->GetPreviewGearType(); }

    private:
        const WXL_CreationOutfitApi* m_api = nullptr;
    };
}

template <>
struct wxl::ServiceTraits<wxl::CreationOutfit>
{
    using Table                           = WXL_CreationOutfitApi;
    static constexpr const char* kName    = WXL_CREATION_OUTFIT_API_NAME;
    static constexpr uint32_t    kVersion = WXL_CREATION_OUTFIT_API_VERSION;
};
