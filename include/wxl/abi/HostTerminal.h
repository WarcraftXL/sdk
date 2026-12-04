// SPDX-License-Identifier: GPL-3.0-or-later
// The wxl.host service: the x86 side of the optional x64 host, published inside Wow.exe by the host's terminal
// extension. An extension finds it at load and works without it when the host is absent. The x64 plugins' own table
// is another ABI, kept with the host.

#ifndef WXL_HOST_TERMINAL_API_H
#define WXL_HOST_TERMINAL_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WXL_HOST_TERMINAL_API_NAME    "wxl.host"
#define WXL_HOST_TERMINAL_API_VERSION 1

/// First and last message ids open to extensions, in both directions.
#define WXL_HOST_MESSAGE_FIRST 520
#define WXL_HOST_MESSAGE_LAST  1023

/// A message from the x64 side, called on the terminal's receiver thread.
typedef void(__cdecl* WXL_HostTerminalMessageFn)(void* user, uint16_t id, const void* payload, uint32_t bytes);

/// A named section and a pair of auto-reset events shared with the plugin's x64 companion. Both sides open the same
/// channel by plugin name and channel name; the object names also carry this process's id, so two game clients never
/// share one. The section is zero-filled when created. Fill structSize with sizeof before the call. The fields are the
/// x64 table's (WXL_HostSharedChannel in the host's plugin header), with the same names and order.
typedef struct WXL_HostSharedChannel
{
    uint32_t structSize;
    uint32_t created;     ///< 1 when this call created the objects, 0 when it attached to objects the peer made.
    uint64_t bytes;       ///< Size of the mapped section, at least the requested size (rounded to a page).
    void*    base;        ///< Start of the mapped section (page aligned).
    void*    eventForX64; ///< Native event handle: this side signals it, the x64 side waits on it.
    void*    eventForX86; ///< Native event handle: the x64 side signals it, this side waits on it.
    void*    internal;    ///< Owned by the host extension; do not touch.
} WXL_HostSharedChannel;

typedef struct WXL_HostTerminalApi
{
    uint32_t structSize;
    uint32_t apiVersion;

    /// 1 once the x64 process has completed its handshake, 0 before.
    int(__cdecl* IsReady)(void);
    /// Waits for the handshake when the host is started asynchronously; 1 once ready.
    int(__cdecl* EnsureReady)(void);
    /// The x64 process id, 0 while not ready.
    uint32_t(__cdecl* GetEnginePid)(void);
    /// The UTF-8 folder of the host extension, where the x64 executable is.
    const char*(__cdecl* GetHostDir)(void);
    /// Sends a message without a reply (ids WXL_HOST_MESSAGE_FIRST to _LAST, any thread); 1 when sent.
    int(__cdecl* Post)(uint16_t messageId, const void* payload, uint32_t bytes);
    /// Calls the x64 side and waits (ids WXL_HOST_MESSAGE_FIRST to _LAST, any thread). The inline reply and the
    /// arena data are copied into the caller's buffers. 0 when the transport succeeded.
    uint32_t(__cdecl* CallCopy)(uint16_t callKind, const void* request, uint32_t requestBytes, void* reply,
                                uint32_t replyCap, uint32_t* outReplyBytes, void* data, uint32_t dataCap,
                                uint32_t* outDataBytes, uint32_t timeoutMs);
    /// Registers a callback for the x64 side's messages of one id (WXL_HOST_MESSAGE_FIRST to _LAST); 1 when set.
    int(__cdecl* OnMessage)(uint16_t messageId, WXL_HostTerminalMessageFn fn, void* user);
    /// Has the x64 side load a companion x64 plugin (UTF-8 path). settingsUtf8 is the plugin's settings, UTF-8 lines
    /// "key=value" (a line starting with '#' or ';' is a comment), at most 32 KiB, or NULL for none; the plugin reads them
    /// with its GetSetting. expectedProtocol is the protocol version this extension was written for: the load fails
    /// when the plugin declares another (WXL_HostPluginDesc::protocolVersion), with both versions in the error text.
    /// 1 when loaded or already loaded (a repeated load with settings replaces them); 0 with the reason in errorOut.
    int(__cdecl* LoadPlugin)(const char* dllPathUtf8, const char* settingsUtf8, uint32_t expectedProtocol, char* errorOut,
                             uint32_t errorCap);
    /// Replaces all the settings of a loaded plugin, named as it declares itself (WXL_HostPluginDesc::name), with a
    /// block of the same form; the plugin's OnSettings runs on the x64 side afterwards. 1 when sent (the x64 side
    /// ignores an unknown plugin and logs it), 0 when the block is too large or the link is down.
    int(__cdecl* UpdatePluginSettings)(const char* pluginName, const char* settingsUtf8);
    /// Creates or opens the named section and event pair of a plugin's channel (1 to 48 characters of A-Z a-z 0-9 . _;
    /// the plugin name takes '-' too) of at least `bytes` bytes, and fills out. 1 on success; 0 when a name is invalid,
    /// the section exists with a smaller size, or the system refuses.
    int(__cdecl* OpenSharedChannel)(const char* pluginName, const char* channel, uint64_t bytes, WXL_HostSharedChannel* out);
    /// Unmaps the section and closes the events of a channel opened with OpenSharedChannel, then clears `channel`.
    void(__cdecl* CloseSharedChannel)(WXL_HostSharedChannel* channel);
} WXL_HostTerminalApi;

#ifdef __cplusplus
}
#endif

#endif /* WXL_HOST_TERMINAL_API_H */
