// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.sound service: a sound kit as the client's sound engine plays it, the client's own or a retail one. The
// wxl-db2 extension publishes it.

#ifndef WXL_SOUND_API_H
#define WXL_SOUND_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// A sound id is a SoundKit id (SoundKit kept the ids of SoundEntries when it replaced that table). The client plays any
// id of its own SoundEntries.dbc; wxl-db2 builds the others from DBFilesClient\SoundKit.db2 and SoundKitEntry.db2 the
// first time the engine asks for them, so SI2::PlaySoundKit (and everything that calls it) plays a retail id as is.
// This service only describes a kit: playing one is the client's own call.

#define WXL_SOUND_API_NAME    "wxl.sound"
#define WXL_SOUND_API_VERSION 1

/// Where a kit comes from.
#define WXL_SOUND_KIT_NONE 0     // no table holds the id
#define WXL_SOUND_KIT_CLIENT 1   // the client's SoundEntries (the client's own row wins over a retail one)
#define WXL_SOUND_KIT_RETAIL 2   // the retail tables

typedef struct WXL_SoundKitInfo
{
    uint32_t structSize;  // set by the caller: sizeof(WXL_SoundKitInfo)
    int32_t source;       // WXL_SOUND_KIT_*
    int32_t numFiles;     // the files the client picks from (at most 10)
    uint32_t flags;       // the client's: 0x20 no duplicates, 0x200 looping, 0x400 varied pitch, 0x800 varied volume
    float volume;
    float minDistance;    // yards: full volume within
    float distanceCutoff; // yards: silent beyond
    uint32_t soundType;   // retail kits: SoundKit.SoundType (50 ambience, 28 music, 3 footsteps...); 0 for the client's
} WXL_SoundKitInfo;

typedef struct WXL_SoundApi
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// 1 and `out` filled when a kit of that id exists, else 0 (out->source WXL_SOUND_KIT_NONE). Reads the tables
    /// only: no kit is built and the client's sound engine need not be up.
    int(__cdecl* KitInfo)(int32_t kitId, WXL_SoundKitInfo* out);

    /// The path the client opens for file `index` of a kit (0 .. numFiles - 1), or NULL. Valid for the process.
    const char*(__cdecl* KitFile)(int32_t kitId, int32_t index);

    /// How many retail kits the engine was given so far.
    uint32_t(__cdecl* ServedKits)(void);
} WXL_SoundApi;

#ifdef __cplusplus
}
#endif

#endif // WXL_SOUND_API_H
