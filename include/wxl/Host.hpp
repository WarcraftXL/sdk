// SPDX-License-Identifier: GPL-3.0-or-later
// Host: the optional x64 host in C++ (the "wxl.host" service).

#pragma once

#include "wxl/Service.hpp"
#include "wxl/abi/HostTerminal.h"

#include <cstdint>
#include <string>

namespace wxl
{
    /// The x86 side of the x64 host: `Service<Host> host;` then `if (host && host->IsReady())`. Absent when the host
    /// extension is not installed; an extension checks at load and keeps a path without it.
    class Host
    {
    public:
        Host() = default;
        explicit Host(const WXL_HostTerminalApi* api) : m_api(api) {}

        /// True once the x64 process has completed its handshake.
        bool IsReady() const { return m_api->IsReady() != 0; }
        /// Waits for the handshake when the host is started asynchronously.
        bool EnsureReady() const { return m_api->EnsureReady() != 0; }
        /// The x64 process id, 0 while not ready.
        uint32_t EnginePid() const { return m_api->GetEnginePid(); }
        /// The UTF-8 folder of the host extension.
        const char* HostDir() const { return m_api->GetHostDir(); }

        /// Sends a message without a reply (ids WXL_HOST_MESSAGE_FIRST to _LAST).
        bool Post(uint16_t id, const void* payload, uint32_t bytes) const { return m_api->Post(id, payload, bytes) != 0; }

        /// Calls the x64 side and waits; 0 when the transport succeeded.
        uint32_t CallCopy(uint16_t kind, const void* request, uint32_t requestBytes, void* reply, uint32_t replyCap,
                          uint32_t* outReplyBytes, void* data = nullptr, uint32_t dataCap = 0, uint32_t* outDataBytes = nullptr,
                          uint32_t timeoutMs = 10000) const
        {
            return m_api->CallCopy(kind, request, requestBytes, reply, replyCap, outReplyBytes, data, dataCap, outDataBytes,
                                   timeoutMs);
        }

        /// Registers a callback for the x64 side's messages of one id, called on the terminal's receiver thread.
        bool OnMessage(uint16_t id, WXL_HostTerminalMessageFn fn, void* user) const { return m_api->OnMessage(id, fn, user) != 0; }

        /// Has the x64 side load a companion x64 plugin; false with the reason in `error`. `settingsUtf8` holds the
        /// plugin's settings as "key=value" lines (empty for none); `expectedProtocol` is the protocol version this
        /// extension was written for, and a plugin that declares another fails the load with both versions in `error`.
        bool LoadPlugin(const char* dllPathUtf8, const std::string& settingsUtf8, uint32_t expectedProtocol, std::string& error) const
        {
            char buffer[256] = {};
            if (m_api->LoadPlugin(dllPathUtf8, settingsUtf8.empty() ? nullptr : settingsUtf8.c_str(), expectedProtocol, buffer,
                                  sizeof(buffer)) != 0)
            {
                error.clear();
                return true;
            }
            error = buffer[0] ? buffer : "the plugin did not load";
            return false;
        }

        /// Replaces the settings of a loaded plugin, named as it declares itself; its OnSettings runs on the x64 side.
        bool UpdatePluginSettings(const char* pluginName, const std::string& settingsUtf8) const
        {
            return m_api->UpdatePluginSettings(pluginName, settingsUtf8.c_str()) != 0;
        }

        /// Creates or opens the named section and event pair shared with the plugin's x64 side (see
        /// WXL_HostSharedChannel). `out` needs no setup: structSize is filled here.
        bool OpenSharedChannel(const char* pluginName, const char* channel, uint64_t bytes, WXL_HostSharedChannel& out) const
        {
            out            = {};
            out.structSize = sizeof(out);
            return m_api->OpenSharedChannel(pluginName, channel, bytes, &out) != 0;
        }

        /// Unmaps and closes a channel opened with OpenSharedChannel.
        void CloseSharedChannel(WXL_HostSharedChannel& channel) const { m_api->CloseSharedChannel(&channel); }

    private:
        const WXL_HostTerminalApi* m_api = nullptr;
    };

    template <>
    struct ServiceTraits<Host>
    {
        using Table                           = WXL_HostTerminalApi;
        static constexpr const char* kName    = WXL_HOST_TERMINAL_API_NAME;
        static constexpr uint32_t    kVersion = WXL_HOST_TERMINAL_API_VERSION;
    };
}
