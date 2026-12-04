// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-unload-order-check.exe: an extension's Interceptions ended as its DLL unloads, the interceptor first used
// after the extension was built (in its OnStart): the statics end in the reverse order of their construction.

#include "FakeCore.hpp"

#include "wxl/Intercept.hpp"

#include <cstdio>
#include <cstdlib>
#include <vector>

namespace
{
    int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    __declspec(noinline) int __cdecl Add(int a, int b) { return a + b; }
    using AddFn = int(__cdecl*)(int, int);

    /// Counts the handlers alive: one per copy a handler's capture is in.
    int g_alive = 0;
    struct Probe
    {
        Probe() { ++g_alive; }
        Probe(const Probe&) { ++g_alive; }
        ~Probe() { --g_alive; }
    };

    void FailAtExit(const char* why)
    {
        std::printf("FAIL %s\n", why);
        std::fflush(stdout);
        std::_Exit(1);
    }

    /// What Export<T> is in an extension's DLL: a static built before the core loads it, whose members end as
    /// the DLL unloads, after every static built later.
    struct Extension
    {
        std::vector<wxl::Interception> interceptions;

        ~Extension()
        {
            if (g_alive != 2) FailAtExit("the interceptor's handlers ended before the Interceptions that own them");
            interceptions.clear();
            if (g_alive != 0) FailAtExit("a handler outlived its Interception");
            if (wxl::Intercept<AddFn, &Add>().Count() != 0) FailAtExit("the interceptor kept a removed handler");
            std::printf("unload: 2 handler(s) removed after the interceptor's own statics\n");
        }
    };
    Extension g_extension;
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    static WXL_Api api = fake::MakeApi();
    CHECK(wxl::Bind(&api, "unload-order-check"));

    // OnStart: the interceptor is first used now, after the extension was built.
    auto& add = wxl::Intercept<AddFn, &Add>();
    g_extension.interceptions.push_back(add.Before([probe = Probe{}](auto&) {}));
    g_extension.interceptions.push_back(add.After([probe = Probe{}](auto&) {}));
    CHECK(add.Attached() && add.Count() == 2 && g_alive == 2);

    // One removed and put back while the extension runs.
    g_extension.interceptions.back().Remove();
    CHECK(add.Count() == 1 && g_alive == 1);
    g_extension.interceptions.back() = add.After([probe = Probe{}](auto&) {});
    CHECK(add.Count() == 2 && g_alive == 2);

    std::printf("%d failure(s)\n", g_failures);
    return g_failures == 0 ? 0 : 1; // then the statics end: the extension's ~Extension checks the order
}
