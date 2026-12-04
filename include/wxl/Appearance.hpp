// SPDX-License-Identifier: GPL-3.0-or-later
// Appearance: the wxl.appearance service in C++.

#pragma once

#include "wxl/Service.hpp"
#include "wxl/abi/Appearance.h"

namespace wxl
{
    /// Appearance recipes and customization options, which the wxl-db2 extension publishes:
    /// `Service<Appearance> appearance;` then
    /// `if (const WXL_AppearanceApi* api = appearance->Table())`. Absent when wxl-db2 is not installed.
    class Appearance
    {
    public:
        Appearance() = default;
        explicit Appearance(const WXL_AppearanceApi* api) : m_api(api) {}

        /// The C table; null when its structSize does not cover every member this header declares.
        const WXL_AppearanceApi* Table() const
        {
            return m_api && m_api->structSize >= sizeof(WXL_AppearanceApi) ? m_api : nullptr;
        }

    private:
        const WXL_AppearanceApi* m_api = nullptr;
    };
}

template <>
struct wxl::ServiceTraits<wxl::Appearance>
{
    using Table                           = WXL_AppearanceApi;
    static constexpr const char* kName    = WXL_APPEARANCE_API_NAME;
    static constexpr uint32_t    kVersion = WXL_APPEARANCE_API_VERSION;
};
