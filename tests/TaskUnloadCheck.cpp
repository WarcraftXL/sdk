// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-task-unload-check.exe: an extension's task, waiting as its DLL unloads, the scheduler first used after the
// extension was built (in its OnStart): the statics end in the reverse order of their construction, so the
// awaiter ends after the scheduler's own static, and the scheduler's frame tick must end with the extension.

#include "FakeCore.hpp"

#include "wxl/Export.hpp"
#include "wxl/Task.hpp"

#include <cstdio>
#include <cstdlib>

namespace
{
    int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    using Scheduler = wxl::detail::Scheduler;
    constexpr uint32_t kUpdate = uint32_t(wxl::events::Event::OnUpdate);

    void FailAtExit(const char* why)
    {
        std::printf("FAIL %s\n", why);
        std::fflush(stdout);
        std::_Exit(1);
    }

    bool g_resumed = false;

    /// Built before the extension, so it ends after it: what the unload left behind.
    struct Witness
    {
        ~Witness()
        {
            if (Scheduler::Get().Waiting() != 0) FailAtExit("an awaiter ended without leaving the scheduler");
            if (fake::Live(kUpdate) != 0) FailAtExit("the scheduler's frame tick outlived the extension");
            if (g_resumed) FailAtExit("a task resumed while its extension unloaded");
            std::printf("unload: the awaiter left a live scheduler, and no frame tick is left\n");
        }
    };
    Witness g_witness;

    wxl::Task WaitLong()
    {
        co_await wxl::Delay(60.0f);
        g_resumed = true;
    }

    /// An extension whose task waits when the DLL unloads: its ~WaitsAtUnload runs after Stop, before its
    /// members (the task, and the awaiter in its frame) end.
    class WaitsAtUnload : public wxl::Extension
    {
    public:
        void OnStart() override { task = WaitLong(); } // the scheduler is first used here

        ~WaitsAtUnload() override
        {
            const std::size_t waiting = Scheduler::Get().Waiting();
            const uint32_t    ticks   = fake::Live(kUpdate);
            std::printf("unload: ~T sees %zu waiter(s) in the scheduler, %u frame tick(s) connected\n", waiting, ticks);
            if (waiting != 1) FailAtExit("the scheduler ended before the extension's awaiters");
            if (ticks != 0) FailAtExit("the scheduler's frame tick is still connected once the extension stopped");
        }

        wxl::Task task;
    };
}

wxl::Export<WaitsAtUnload> g_extension;

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    static const WXL_Api api = fake::MakeApi();
    CHECK(wxl::detail::Load(&api) == 1);
    CHECK(Scheduler::Get().Waiting() == 1 && fake::Live(kUpdate) == 1);

    for (int i = 0; i < 3; ++i) fake::Raise<wxl::events::Event::OnUpdate>({ 0.016f, uint32_t(16 * i) });
    CHECK(!g_resumed && !g_extension->task.Done());

    std::printf("%d failure(s)\n", g_failures);
    return g_failures == 0 ? 0 : 1; // then the statics end: ~WaitsAtUnload and the Witness check the order
}
