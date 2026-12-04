// SPDX-License-Identifier: GPL-3.0-or-later
// Db2: the wxl.db2 service in C++.

#pragma once

#include "wxl/Service.hpp"
#include "wxl/abi/Db2.h"

namespace wxl
{
    /// The table id and version a catalogue table's API is asked for; wxl/db2/<Table>.h declares it for its table.
    template <class Api>
    struct Db2TableTraits;

    /// The catalogue's tables the wxl-db2 extension publishes, as typed function tables: `Service<Db2> db2;` then
    /// db2->Get<WXL_Db2ChrRacesApi>(), with wxl/db2/ChrRaces.h included. Absent when wxl-db2 is not installed.
    class Db2
    {
    public:
        Db2() = default;
        explicit Db2(const WXL_Db2Api* api) : m_api(api) {}

        /// Whether the service is there.
        explicit operator bool() const { return m_api != nullptr; }

        /// The C table, for the members this class does not wrap (Open and the reads by name).
        const WXL_Db2Api* Table() const { return m_api; }

        /// The function table of `Api` (e.g. WXL_Db2ChrRacesApi), for the version its header knows; null when the
        /// service is absent or does not hold the table at that version. The table stays valid for the process.
        template <class Api>
        const Api* Get() const
        {
            using Traits = Db2TableTraits<Api>;
            if (!m_api || m_api->structSize < sizeof(WXL_Db2Api)) return nullptr;
            return static_cast<const Api*>(m_api->Table(Traits::kId, Traits::kVersion));
        }

    private:
        const WXL_Db2Api* m_api = nullptr;
    };
}

template <>
struct wxl::ServiceTraits<wxl::Db2>
{
    using Table                           = WXL_Db2Api;
    static constexpr const char* kName    = WXL_DB2_API_NAME;
    static constexpr uint32_t    kVersion = WXL_DB2_API_VERSION;
};
