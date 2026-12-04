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
    /// Has the x64 side load a companion x64 plugin (UTF-8 path). 1 when loaded or already loaded; 0 with the
    /// reason in errorOut.
    int(__cdecl* LoadPlugin)(const char* dllPathUtf8, char* errorOut, uint32_t errorCap);
} WXL_HostTerminalApi;

#ifdef __cplusplus
}
#endif

#endif /* WXL_HOST_TERMINAL_API_H */
