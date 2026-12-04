// SPDX-License-Identifier: GPL-3.0-or-later
// ModelData: the wxl.modeldata service in C++.

#pragma once

#include "wxl/Service.hpp"
#include "wxl/abi/ModelData.h"

namespace wxl
{
    /// ModelFileData rows by FileDataID or by model path, which the wxl-db2 extension publishes:
    /// `Service<ModelData> modelData;` then
    /// `if (const WXL_ModelDataApi* api = modelData->Table())`. Absent when wxl-db2 is not installed.
    class ModelData
    {
    public:
        ModelData() = default;
        explicit ModelData(const WXL_ModelDataApi* api) : m_api(api) {}

        /// The C table; null when its structSize does not cover every member this header declares.
        const WXL_ModelDataApi* Table() const
        {
            return m_api && m_api->structSize >= sizeof(WXL_ModelDataApi) ? m_api : nullptr;
        }

    private:
        const WXL_ModelDataApi* m_api = nullptr;
    };
}

template <>
struct wxl::ServiceTraits<wxl::ModelData>
{
    using Table                           = WXL_ModelDataApi;
    static constexpr const char* kName    = WXL_MODEL_DATA_API_NAME;
    static constexpr uint32_t    kVersion = WXL_MODEL_DATA_API_VERSION;
};
