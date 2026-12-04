// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.fdid service: FileDataID and material id to the canonical path the client opens. The wxl-db2 extension
// publishes it.

#ifndef WXL_FDID_API_H
#define WXL_FDID_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Names come from the archives' `DBFilesClient\TextureFilePath.db2` and `ModelFilePath.db2` (FileDataID -> path
// tables), then the current map's (`World\Maps\<map>\DBFilesClient\...`), a later table winning. No listfile.csv
// is read unless the developer setting `ListfileFallback` is on. A returned path stays valid for the process.

#define WXL_FDID_API_NAME    "wxl.fdid"
#define WXL_FDID_API_VERSION 1

typedef struct WXL_FdidApi
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// MaterialResourcesID -> texture path, or NULL. Picks the file of `usageHint` (TextureFileData
    /// UsageType: 0 base, 1 specular, 2 emissive), else the emissive one, else the first listed.
    const char*(__cdecl* ResolveMaterialTexture)(uint32_t materialResourcesId, uint32_t usageHint);

    /// A FileDataID's canonical path (backslashes), or NULL when no table names it.
    const char*(__cdecl* Name)(uint32_t id);

    /// 1 and the path in `out` (`size` bytes), else 0 and the fallback "fdid\<id>.<extension>".
    int(__cdecl* NameOr)(uint32_t id, const char* extension, char* out, uint32_t size);
} WXL_FdidApi;

#ifdef __cplusplus
}
#endif

#endif // WXL_FDID_API_H
