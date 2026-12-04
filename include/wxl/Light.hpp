// SPDX-License-Identifier: GPL-3.0-or-later
// Light: the wxl.light service in C++.

#pragma once

#include "wxl/Service.hpp"
#include "wxl/abi/Light.h"

#include <cstddef>

namespace wxl
{
    /// The retail lighting the wxl-db2 extension publishes: `Service<Light> light;` then `if (light)`. Absent when wxl-db2
    /// is not installed. The table grows by appending members: the Can* checks tell whether a later member is there.
    class Light
    {
    public:
        Light() = default;
        explicit Light(const WXL_LightApi* api) : m_api(api) {}

        /// The C table, for the members this class does not wrap.
        const WXL_LightApi* Table() const { return m_api; }

        /// The table has the per-set evaluation (EvaluateParams).
        bool CanEvaluateParams() const { return Has(offsetof(WXL_LightApi, EvaluateParams)) && m_api->EvaluateParams; }

        /// The table has the zone light query (ZoneLightsAt).
        bool CanZoneLights() const { return Has(offsetof(WXL_LightApi, ZoneLightsAt)) && m_api->ZoneLightsAt; }

        /// The table has the row reads (LightRows, ParamsRows, SkyboxRows).
        bool CanReadRows() const { return Has(offsetof(WXL_LightApi, SkyboxRows)) && m_api->SkyboxRows; }

    private:
        bool Has(std::size_t member) const { return m_api && m_api->structSize >= member + sizeof(void*); }

        const WXL_LightApi* m_api = nullptr;
    };
}

template <>
struct wxl::ServiceTraits<wxl::Light>
{
    using Table                           = WXL_LightApi;
    static constexpr const char* kName    = WXL_LIGHT_API_NAME;
    static constexpr uint32_t    kVersion = WXL_LIGHT_API_VERSION;
};
