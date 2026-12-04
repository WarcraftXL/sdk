// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-export-fault-check.exe: a fault in the extension's destructor as its DLL unloads. In DLL_PROCESS_DETACH the
// loader swallows it and skips the DLL's remaining static destructors without a word; the Export ends its
// extension under a guard instead, so the fault is logged and the statics built before it still end.
// A C++ exception leaving the end is guarded the same way, with MSVC and with the other compilers.

#include "FakeCore.hpp"

#include "wxl/Export.hpp"

#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <string>

namespace
{
    int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    void FailAtExit(const char* why)
    {
        std::printf("FAIL %s\n", why);
        std::fflush(stdout);
        std::_Exit(1);
    }

    int* volatile g_nowhere = nullptr;
    int           g_stops   = 0;
    bool          g_faulted = false;

    /// The last logged line that says a destructor faulted and contains `text`; empty when none.
    std::string FaultLine(const char* text)
    {
        std::string line;
        for (const std::string& l : fake::g_log)
            if (l.find("destructor faulted") != std::string::npos && l.find(text) != std::string::npos) line = l;
        return line;
    }

    /// Built before the extension, so it ends after it: reached only if the unload went on past the fault.
    struct Witness
    {
        ~Witness()
        {
            if (!g_faulted) FailAtExit("the faulting member was not destroyed");
            if (g_stops != 1) FailAtExit("OnStop did not run once before the extension ended");
            const std::string line = FaultLine("access violation");
            if (line.empty()) FailAtExit("the fault in the extension's destructor was not logged");
            if (line.find("access violation writing 0x00000000") == std::string::npos)
                FailAtExit("the logged fault does not say what was written where");
            std::printf("unload: logged '%s', and the statics built before the extension still end\n", line.c_str());
        }
    };
    Witness g_witness;

    /// A member whose destructor writes through a null pointer.
    struct Faulty
    {
        ~Faulty()
        {
            g_faulted  = true;
            *g_nowhere = 1;
        }
    };

    class FaultsAtUnload : public wxl::Extension
    {
    public:
        void OnStop() override { ++g_stops; }

        Faulty faulty;
    };
}

wxl::Export<FaultsAtUnload> g_extension;

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX); // before the fix the exit faults: no dialog
    static const WXL_Api api = fake::MakeApi();
    CHECK(wxl::detail::Load(&api) == 1);

    // The guard returns what happened, and logs each kind of end that did not complete.
    CHECK(wxl::detail::EndGuarded([](void*) {}, nullptr));
    CHECK(!wxl::detail::EndGuarded([](void*) { *g_nowhere = 1; }, nullptr));
    CHECK(!FaultLine("access violation writing 0x00000000").empty());
#if defined(__cpp_exceptions)
    // An end that throws (a noexcept(false) destructor): a fault too, not an exception unwinding the unload.
    CHECK(!wxl::detail::EndGuarded([](void*) { throw 1; }, nullptr));
    CHECK(!FaultLine("a C++ exception escaped it").empty());
#endif

    std::printf("%d failure(s)\n", g_failures);
    return g_failures == 0 ? 0 : 1; // then the statics end: the extension faults, the Witness checks the log
}
