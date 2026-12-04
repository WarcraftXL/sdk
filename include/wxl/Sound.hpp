// SPDX-License-Identifier: GPL-3.0-or-later
// Sound: the wxl.sound service in C++.

#pragma once

#include "wxl/Service.hpp"
#include "wxl/abi/Sound.h"

namespace wxl
{
    /// Sound kits as the client's sound engine plays them, which the wxl-db2 extension publishes:
    /// `Service<Sound> sound;` then
    /// `if (const WXL_SoundApi* api = sound->Table())`. Absent when wxl-db2 is not installed.
    class Sound
    {
    public:
        Sound() = default;
        explicit Sound(const WXL_SoundApi* api) : m_api(api) {}

        /// The C table; null when its structSize does not cover every member this header declares.
        const WXL_SoundApi* Table() const
        {
            return m_api && m_api->structSize >= sizeof(WXL_SoundApi) ? m_api : nullptr;
        }

    private:
        const WXL_SoundApi* m_api = nullptr;
    };
}

template <>
struct wxl::ServiceTraits<wxl::Sound>
{
    using Table                           = WXL_SoundApi;
    static constexpr const char* kName    = WXL_SOUND_API_NAME;
    static constexpr uint32_t    kVersion = WXL_SOUND_API_VERSION;
};
