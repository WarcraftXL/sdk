// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.progress service: a native progress window the core shows while an extension prepares work at the
// "startup" and "before-archives" start stages, before the game window exists.

#ifndef WXL_PROGRESS_API_H
#define WXL_PROGRESS_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_PROGRESS_API_NAME    "wxl.progress"
#define WXL_PROGRESS_API_VERSION 1

/// WXL_ProgressDesc::flags: the window shows a cancel button.
#define WXL_PROGRESS_ALLOW_CANCEL  1
/// WXL_ProgressDesc::flags: the bar is a marquee, whatever the totals.
#define WXL_PROGRESS_INDETERMINATE 2

/// Names one open progress window; id 0 is no window.
typedef struct WXL_ProgressHandle
{
    uint64_t id;
} WXL_ProgressHandle;

/// What Open shows. Strings are UTF-8.
typedef struct WXL_ProgressDesc
{
    uint32_t    structSize;
    uint32_t    flags;           ///< WXL_PROGRESS_*
    const char* titleUtf8;       ///< NULL: the default title
    const char* messageUtf8;     ///< the initial status message, may span lines
    const char* cancelLabelUtf8; ///< NULL: the default label
    uint32_t    total;           ///< 0: a marquee until Update gives a total above 0
} WXL_ProgressDesc;

typedef struct WXL_ProgressApi
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// Opens a window described by `desc` and writes its handle to `out`. Returns 1, or 0 when the window could
    /// not be made (`out` then holds id 0).
    int(__cdecl* Open)(const WXL_ProgressDesc* desc, WXL_ProgressHandle* out);

    /// Sets the position to `current` of `total` and the status message to `messageUtf8`.
    void(__cdecl* Update)(WXL_ProgressHandle handle, uint32_t current, uint32_t total, const char* messageUtf8);

    /// Nonzero once the user has asked to cancel.
    int(__cdecl* IsCancelled)(WXL_ProgressHandle handle);

    /// Closes the window.
    void(__cdecl* Close)(WXL_ProgressHandle handle);
} WXL_ProgressApi;

#ifdef __cplusplus
}
#endif

#endif /* WXL_PROGRESS_API_H */
