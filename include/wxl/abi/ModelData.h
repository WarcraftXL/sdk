// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.modeldata service: ModelFileData rows (LOD count, bounds, resources) by model. The wxl-db2 extension
// publishes it.

#ifndef WXL_MODEL_DATA_API_H
#define WXL_MODEL_DATA_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// The table loads on the first call; every call is safe before that and after a failed load.

#define WXL_MODEL_DATA_API_NAME    "wxl.modeldata"
#define WXL_MODEL_DATA_API_VERSION 1

typedef struct WXL_ModelFileData
{
    uint32_t fileDataId;
    uint32_t flags;
    uint32_t lodCount; ///< reduced skin profiles beyond the base one; 0 when none
    uint32_t modelResourcesId;
    float    geoBox[6];
} WXL_ModelFileData;

typedef struct WXL_ModelDataApi
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// 1 once the table decoded.
    int(__cdecl* Loaded)(void);
    /// Why the load failed; "" otherwise, never NULL.
    const char*(__cdecl* Error)(void);
    uint32_t(__cdecl* RowCount)(void);

    /// Model path (either separator, any case, extension optional) -> FileDataID; 0 when unknown.
    uint32_t(__cdecl* FileDataIdForPath)(const char* modelPath);

    /// @return 0 when the table has no row for this id (out untouched).
    int(__cdecl* Lookup)(uint32_t fileDataId, WXL_ModelFileData* out);

    /// FileDataIdForPath then Lookup. @return 0 when either misses.
    int(__cdecl* LookupByPath)(const char* modelPath, WXL_ModelFileData* out);
} WXL_ModelDataApi;

#ifdef __cplusplus
}
#endif

#endif // WXL_MODEL_DATA_API_H
