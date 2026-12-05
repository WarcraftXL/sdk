// SPDX-License-Identifier: GPL-3.0-or-later
// StreamScratch: the wxl.stream-scratch service in C++.
//
//     Service<StreamScratch> scratch;
//     if (scratch) scratch->ClaimParticleLocks("my-extension", &InParticles);

#pragma once

#include "wxl/Service.hpp"
#include "wxl/abi/StreamScratch.h"

namespace wxl
{
    /// The stream scratch the wxl-engine-fixes extension publishes. Absent when it is not installed.
    class StreamScratch
    {
    public:
        StreamScratch() = default;
        explicit StreamScratch(const WXL_StreamScratchApi* api) : m_api(api) {}

        /// The C table, for the members this class does not wrap.
        const WXL_StreamScratchApi* Table() const { return m_api; }

        /// Declares that `owner` holds the stream locks made while `inParticles` answers nonzero (the particles' build
        /// in a scratch of its own). False when another extension holds them already or an argument is null.
        bool ClaimParticleLocks(const char* owner, WXL_StreamParticlesTest inParticles) const
        {
            return m_api->ClaimParticleLocks(owner, inParticles) != 0;
        }

    private:
        const WXL_StreamScratchApi* m_api = nullptr;
    };
}

template <>
struct wxl::ServiceTraits<wxl::StreamScratch>
{
    using Table                           = WXL_StreamScratchApi;
    static constexpr const char* kName    = WXL_STREAM_SCRATCH_API_NAME;
    static constexpr uint32_t    kVersion = WXL_STREAM_SCRATCH_API_VERSION;
};
