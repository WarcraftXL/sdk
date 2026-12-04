// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.db2 service: the catalogue's tables, each as a typed API (Table) or read by name (Open). The wxl-db2
// extension publishes it.

#ifndef WXL_DB2_API_H
#define WXL_DB2_API_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// A table handle (Open) and a row handle are opaque: only wxl-db2 dereferences them. The catalogue's tables are the
// ones of wxl/db2/<Table>.h; a consumer never supplies a layout.

#define WXL_DB2_API_NAME    "wxl.db2"
#define WXL_DB2_API_VERSION 1

typedef struct WXL_Db2Api
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// The function table of a catalogue table, to cast to WXL_Db2<Table>Api (wxl/db2/<Table>.h; its
    /// WXL_DB2_TABLE_<TABLE> and WXL_DB2_<TABLE>_API_VERSION are the arguments; wxl/Db2.hpp does it by type). The
    /// table stays valid for the process and is the same at each call; the table's file is read at the first call of
    /// one of its entries. A `version` below the table's gets the table too (a newer one only appends).
    /// @return NULL for an unknown `tableId` or a `version` above the table's.
    const void*(__cdecl* Table)(uint32_t tableId, uint32_t version);

    /// Reads and decodes the catalogue table named `name` (the definition's name, e.g. "ChrRaces", ASCII letters in
    /// either case). @return a handle to Release, or NULL with the reason in errorBuf (which may be NULL).
    void*(__cdecl* Open)(const char* name, char* errorBuf, size_t errorBufSize);

    /// Frees a handle from Open. The table itself stays decoded while another handle or its API holds it.
    void(__cdecl* Release)(void* table);

    /// Reads the file of the table named `name` now (the locale's file first) and decodes it on a thread of its own,
    /// then returns: the decoding of a large table no longer stops the frame that needs it. The next Open or first
    /// call of the table's API takes that table, waiting for the thread if it has not finished. Call it from the
    /// client's main thread. @return 1 when the reading started now or earlier or the table is loaded, 0 when the
    /// name is unknown, the file cannot be read or the table was refused.
    int(__cdecl* Prefetch)(const char* name);

    /// Row count and row handles by position or id; NULL when absent.
    uint32_t(__cdecl* RowCount)(void* table);
    const void*(__cdecl* RowAt)(void* table, uint32_t index);
    const void*(__cdecl* FindRow)(void* table, uint32_t id);

    uint32_t(__cdecl* RowId)(const void* row);
    uint32_t(__cdecl* RowParentId)(const void* row);

    /// A field's value by the catalogue's name for it (the definition's field name, case as written); element 0 for
    /// scalars, 0 when unknown. A sparse table's string field gives its place in the table's text.
    uint32_t(__cdecl* Value)(void* table, const void* row, const char* field, uint32_t element);
    size_t(__cdecl* FieldIndex)(void* table, const char* field);
    size_t(__cdecl* ElementCount)(void* table, const char* field);

    /// A relation's key for one row, by the relation's name in the definition: a row id for FindRow on the target
    /// table. 0 for a relation the definition does not declare.
    uint32_t(__cdecl* RelationKey)(void* table, const void* row, const char* relation);

    uint32_t(__cdecl* LayoutHash)(void* table);
    uint32_t(__cdecl* TableHash)(void* table);

    /// A string field's text by name, valid until Release: "" when the row holds no string, NULL when the field is
    /// unknown or not a string column (an uncompressed 32-bit one; in a sparse table, one the catalogue declares a
    /// string), or the element or offset is out of range.
    const char*(__cdecl* String)(void* table, const void* row, const char* field, uint32_t element);
} WXL_Db2Api;

#ifdef __cplusplus
}
#endif

#endif // WXL_DB2_API_H
