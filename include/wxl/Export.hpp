// SPDX-License-Identifier: GPL-3.0-or-later
// Export<MyExtension> extension;: the DLL's entry points, its name and version taken from its wxl.json.

#pragma once

#include "wxl/Core.hpp"
#include "wxl/Extension.hpp"
#include "wxl/Log.hpp"
#include "wxl/detail/Manifest.hpp"

#include <cstdint>
#include <format>
#include <new>
#include <string>
#include <string_view>

namespace wxl
{
    namespace detail
    {
        /// The one exported extension of this DLL, set when its Export is constructed.
        struct Exported
        {
            void (*start)(void* extension) = nullptr;
            void*    extension             = nullptr;
            uint32_t exports               = 0;
            bool     started               = false;
        };
        inline Exported g_exported;

        inline Identity& ThisIdentity()
        {
            static Identity identity = ReadIdentity(&g_exported);
            return identity;
        }

        inline const WXL_PluginInfo* Query()
        {
            const Identity& id = ThisIdentity();
            static const WXL_PluginInfo info = { sizeof(WXL_PluginInfo), WXL_API_VERSION, id.name, id.packed,
                                                 WXL_CLIENT_BUILD, WXL_SDK_VERSION };
            return &info;
        }

        inline int Load(const WXL_Api* api)
        {
            const Identity& id = ThisIdentity();
            if (!Bind(api, id.name, id.version)) return 0;
            if (g_exported.exports != 1)
            {
                Log::Error("{}: one Export per DLL; this one has {}", id.name, g_exported.exports);
                return 0;
            }
            Boundary([] { g_exported.start(g_exported.extension); });
            g_exported.started = true;
            return 1;
        }

        /// Logs a fault raised while the extension ended: what, where, and in which module.
        inline void LogEndFault(const seh::Fault& fault)
        {
            std::string what;
            std::string where;
            if (fault.code == seh::kCppException)
            {
                // Raised by MSVC for a C++ exception, and by Boundary for the other compilers: the address is
                // the raising call inside a system module, which says nothing about the extension.
                what = "a C++ exception escaped it";
            }
            else
            {
                what = fault.code == EXCEPTION_ACCESS_VIOLATION
                           ? std::format("access violation {} 0x{:08X}", fault.write ? "writing" : "reading", fault.target)
                           : std::format("exception 0x{:08X}", static_cast<uint32_t>(fault.code));
                where = std::format(" at 0x{:08X}", fault.address);
                HMODULE module = nullptr;
                char    path[MAX_PATH];
                if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                           GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                       reinterpret_cast<LPCSTR>(fault.address), &module) &&
                    GetModuleFileNameA(module, path, MAX_PATH))
                {
                    std::string_view file = path;
                    file.remove_prefix(file.find_last_of("\\/") + 1); // none: npos + 1 is 0
                    where += std::format(" ({}+0x{:X})", file, fault.address - reinterpret_cast<uintptr_t>(module));
                }
            }
            Log::Error("unloading: the extension's destructor faulted ({}{}); the members it had not ended yet "
                       "are left as they are, and the unload goes on",
                       what, where);
        }

        /// Runs end(object) under a guard. A fault in DLL_PROCESS_DETACH is otherwise swallowed by the loader,
        /// which skips the DLL's remaining static destructors without a word. No destructor may live here.
        /// A C++ exception is a fault like the others for both compilers: MSVC raises it as a structured
        /// exception, and Boundary turns it into seh::kCppException where it is not one. A destructor is
        /// noexcept unless declared otherwise, so only a noexcept(false) one lets an exception reach this far.
        /// Returns false when end(object) did not complete.
        inline bool EndGuarded(void (*end)(void*), void* object)
        {
            bool ended = false;
            WXL_SEH_TRY(seh::Catch::Any)
            {
                Boundary([&] { end(object); });
                ended = true;
            }
            WXL_SEH_EXCEPT
            {
                LogEndFault(WXL_SEH_FAULT());
            }
            return ended;
        }
    }

    /// Makes T, a class derived from Extension, the extension of this DLL: `Export<MyPanel> extension;`
    /// at namespace scope, once per DLL. The core then starts it, and stops it when the DLL unloads; T then
    /// ends under a guard, so a fault in its destructor is logged instead of silently cutting the unload short.
    template <class T>
    class Export
    {
        static_assert(std::is_base_of_v<Extension, T>, "Export<T>: T derives from wxl::Extension");
        static_assert(std::is_default_constructible_v<T>, "Export<T>: T needs a default constructor");

    public:
        Export()
        {
            ::new (static_cast<void*>(m_storage)) T;
            detail::g_exported.start     = [](void* e) { detail::Lifecycle<T>::Start(*static_cast<T*>(e)); };
            detail::g_exported.extension = &Get();
            ++detail::g_exported.exports;
        }

        /// Stops the extension if it started, then ends it under the guard.
        ~Export()
        {
            T& extension = Get();
            if (detail::g_exported.started && detail::g_exported.extension == &extension)
            {
                detail::g_exported.started = false;
                detail::Lifecycle<T>::Stop(extension);
            }
            detail::EndGuarded([](void* e) { static_cast<T*>(e)->~T(); }, &extension);
        }

        Export(const Export&)            = delete;
        Export& operator=(const Export&) = delete;

        T&       operator*() { return Get(); }
        T*       operator->() { return &Get(); }
        const T* operator->() const { return &Get(); }

    private:
        /// Defined once per Export type: a second Export in the same file does not compile.
        friend void OneExportPerDll() {}

        T&       Get() { return *std::launder(reinterpret_cast<T*>(m_storage)); }
        const T& Get() const { return *std::launder(reinterpret_cast<const T*>(m_storage)); }

        /// The extension, built by the constructor and ended by hand: its end runs under a guard.
        alignas(T) unsigned char m_storage[sizeof(T)];
    };
}

extern "C" WXL_EXPORT inline const WXL_PluginInfo* WXL_CDECL WXL_Query(void)
{
    return ::wxl::detail::Query();
}

extern "C" WXL_EXPORT inline int WXL_CDECL WXL_Load(const WXL_Api* api)
{
    return ::wxl::detail::Load(api);
}
