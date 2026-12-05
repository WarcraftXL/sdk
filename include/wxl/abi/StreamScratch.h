// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.stream-scratch service: the client's stream buffer locks (CGxDeviceD3d::BufLock of a GxPoolUsage_Stream pool)
// filled in ordinary memory, then copied into the device's buffer at the unlock. The wxl-engine-fixes extension publishes
// it; the table grows by appending members, so a consumer reads a member only when structSize covers it. Every function
// is __cdecl.
//
// The particles: an extension that builds the particles' vertices itself (in a scratch of its own, then copied into the
// device's buffer) holds the stream locks made inside that build. It says so once, at its start (ClaimParticleLocks),
// with a test the publisher calls on the main thread at each stream lock: a lock made while the test answers nonzero is
// left to the client, untouched. Without a claim, the publisher treats a particle lock as any other stream lock.

#ifndef WXL_STREAM_SCRATCH_API_H
#define WXL_STREAM_SCRATCH_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_STREAM_SCRATCH_API_NAME    "wxl.stream-scratch"
#define WXL_STREAM_SCRATCH_API_VERSION 1

/// Called by the publisher on the main thread, inside CGxDeviceD3d::BufLock, at each stream lock: nonzero when the lock
/// is made inside the claimant's particle build. It must be cheap, must not lock a buffer, and must stay callable for the
/// life of the process.
typedef uint32_t(__cdecl* WXL_StreamParticlesTest)(void);

typedef struct WXL_StreamScratchApi
{
    uint32_t structSize; ///< members are only ever appended: check it before using a newer one
    uint32_t apiVersion;

    /// Declares that `owner` (an extension's id, kept by pointer: a string that lives as long as the process) holds the
    /// stream locks made while `inParticles` answers nonzero: the publisher leaves them to the client from the next lock
    /// on. Call it once, at the claimant's start. @return 1 when taken; 0 when another extension holds them already (the
    /// first claim stays) or an argument is null.
    uint32_t(__cdecl* ClaimParticleLocks)(const char* owner, WXL_StreamParticlesTest inParticles);
} WXL_StreamScratchApi;

#ifdef __cplusplus
}
#endif

#endif // WXL_STREAM_SCRATCH_API_H
