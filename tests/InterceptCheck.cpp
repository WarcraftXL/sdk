// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-intercept-check.exe: Before, Replace and After on this executable's functions, one per convention.

#include "FakeCore.hpp"

#include "wxl/Intercept.hpp"

#include <cstdio>
#include <string>

namespace
{
    int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    __declspec(noinline) int __cdecl Add(int a, int b) { return a + b; }
    __declspec(noinline) int __stdcall Scale(int a, float f) { return int(a * f); }
    __declspec(noinline) void __fastcall Note(void* self, void* edx, const char* text)
    {
        (void)edx;
        *static_cast<std::string*>(self) += text;
    }

    using AddFn   = int(__cdecl*)(int, int);
    using ScaleFn = int(__stdcall*)(int, float);
    using NoteFn  = void(__fastcall*)(void*, void*, const char*);

    /// A float result, as the client's methods return one: in ST0, whatever the extension compiles to.
    __declspec(noinline) float __fastcall Lerp(void* self, void* edx, float t)
    {
        (void)edx;
        return *static_cast<const float*>(self) * t;
    }
    using LerpFn = float(__fastcall*)(void*, void*, float);

    // A client function that leaves through a script error: a jump to an earlier frame that unwinds nothing, as
    // the client's own CRT longjmp does (a library one would run destructors, which is not what is checked).
    struct RawJmp { void *ebx, *esi, *edi, *ebp, *esp, *eip, *seh; };
    RawJmp g_escape;
    bool   g_leave = false;

    // The two jumps are asm only, as a naked function must be. RawSet returns twice, which clang is told.
#if defined(__clang__)
#define RAW_RETURNS_TWICE __attribute__((returns_twice))
#else
#define RAW_RETURNS_TWICE
#endif
    /// Saves the registers, the stack pointer, the return address and the SEH chain head of its caller.
    __declspec(naked) RAW_RETURNS_TWICE int __cdecl RawSet(RawJmp*)
    {
        __asm
        {
            mov eax, [esp + 4]
            mov [eax], ebx
            mov [eax + 4], esi
            mov [eax + 8], edi
            mov [eax + 12], ebp
            lea ecx, [esp + 4]
            mov [eax + 16], ecx
            mov ecx, [esp]
            mov [eax + 20], ecx
            mov ecx, fs:[0]
            mov [eax + 24], ecx
            xor eax, eax
            ret
        }
    }
    /// Restores what RawSet saved and resumes after it with 1 in EAX.
    __declspec(naked) void __cdecl RawJump(RawJmp*)
    {
        __asm
        {
            mov edx, [esp + 4]
            mov ebx, [edx]
            mov esi, [edx + 4]
            mov edi, [edx + 8]
            mov ebp, [edx + 12]
            mov ecx, [edx + 24]
            mov fs:[0], ecx
            mov esp, [edx + 16]
            mov eax, 1
            jmp dword ptr [edx + 20]
        }
    }
    __declspec(noinline) int __cdecl Mul(int a, int b)
    {
        if (g_leave) RawJump(&g_escape);
        return a * b;
    }
    using MulFn = int(__cdecl*)(int, int);

    // What the fake core's attach saw: the detour the client would now call.
    void* g_detour[5] = {};
    int __cdecl FakeInterceptAttach(const char*, uintptr_t target, void* detour, void** original)
    {
        const int slot = target == uintptr_t(&Mul) ? 4 : target == uintptr_t(&Add) ? 0 : target == uintptr_t(&Scale) ? 1
                       : target == uintptr_t(&Lerp) ? 3 : 2;
        g_detour[slot] = detour;
        *original      = reinterpret_cast<void*>(target); // the next link: the function itself
        return 1;
    }
    uint32_t __cdecl FakeSelf() { return 1; }
    bool     g_disabled = false;
    int __cdecl FakeRun(uint32_t, void(__cdecl* fn)(void*), void* context)
    {
        if (g_disabled) return WXL_E_EXPIRED;
        WXL_SEH_TRY(wxl::seh::Catch::Any)
        {
            fn(context);
            return WXL_OK;
        }
        WXL_SEH_EXCEPT
        {
            g_disabled = true;
            return WXL_E_EXPIRED;
        }
    }

    /// The detour of Mul, called while Mul leaves by RawJump back into this frame.
    __declspec(noinline) void CallMulThatLeaves()
    {
        g_leave = true;
        if (RawSet(&g_escape) == 0) reinterpret_cast<MulFn>(g_detour[4])(2, 3);
        g_leave = false;
    }

    int CallAdd(int a, int b) { return reinterpret_cast<AddFn>(g_detour[0])(a, b); }
    int CallScale(int a, float f) { return reinterpret_cast<ScaleFn>(g_detour[1])(a, f); }
    void CallNote(std::string& s, const char* t) { reinterpret_cast<NoteFn>(g_detour[2])(&s, nullptr, t); }

    /// Calls the detour as the client does and takes the result from ST0, not from what the compiler expects.
    __declspec(noinline) float CallLerpFromX87(void* self, float t)
    {
        void* fn = g_detour[3];
        float result;
        __asm
        {
            push t
            mov ecx, self
            xor edx, edx
            call fn
            fstp result
        }
        return result;
    }
}

int main()
{
    static WXL_Api api  = fake::MakeApi();
    api.InterceptAttach = &FakeInterceptAttach;
    api.Self            = &FakeSelf;
    api.Run             = &FakeRun;
    CHECK(wxl::Bind(&api, "intercept-check"));

    auto& add = wxl::Intercept<AddFn, &Add>();
    CHECK(!add.Attached());

    // Before: an argument changed; priority orders the handlers.
    std::string order;
    {
        auto late  = add.Before([&](auto&) { order += "2"; }, wxl::priority::Last);
        auto early = add.Before([&](auto& call) { order += "1"; call.template Arg<0>() = 10; });
        CHECK(add.Attached() && g_detour[0] && add.Count() == 2);
        CHECK(CallAdd(1, 2) == 12 && order == "12");
    }
    CHECK(add.Count() == 0 && CallAdd(1, 2) == 3);

    // Before returning early: the function and the Replace are skipped, After still runs.
    {
        bool replaced = false, after = false;
        auto skip    = add.Before([](auto& call) { if (call.template Arg<0>() < 0) call.Return(-1); });
        auto replace = add.Replace([&](auto& call) { replaced = true; return call.Original() * 2; });
        auto seen    = add.After([&](auto& call) { after = true; call.Result() += 1; });
        CHECK(CallAdd(2, 3) == 11 && replaced && after);
        replaced = after = false;
        CHECK(CallAdd(-5, 3) == 0 && !replaced && after);
    }

    // stdcall: the result changed After; a handler calling the function itself passes through.
    {
        auto& scale = wxl::Intercept<ScaleFn, &Scale>();
        int   inner = 0;
        auto  after = scale.After([&](auto& call) {
            inner = CallScale(10, 0.5f); // re-entry: no handler
            call.Result() = call.Result() + 100;
        });
        CHECK(CallScale(4, 2.0f) == 108 && inner == 5);
    }

    // fastcall (a thiscall method, as the offsets write it): void, Replace skipping the function.
    {
        auto&       note = wxl::Intercept<NoteFn, &Note>();
        std::string text;
        auto        before = note.Before([](auto& call) { call.template Arg<2>() = "changed "; });
        CallNote(text, "original ");
        CHECK(text == "changed ");
        auto replace = note.Replace([](auto& call) {
            *static_cast<std::string*>(call.template Arg<0>()) += "[";
            call.Original();
            *static_cast<std::string*>(call.template Arg<0>()) += "]";
        });
        CallNote(text, "x");
        CHECK(text == "changed [changed ]");
    }

    // A float result: the interceptor gives it back in ST0, changed or not.
    {
        auto&       lerp  = wxl::Intercept<LerpFn, &Lerp>();
        float       base  = 3.0f;
        float       seen  = 0.0f;
        auto        after = lerp.After([&](auto& call) { seen = call.Result(); call.Result() += 0.5f; });
        CHECK(CallLerpFromX87(&base, 2.0f) == 6.5f && seen == 6.0f);
    }

    // A handler that faults: the extension is disabled, the call goes on as without it.
    {
        auto fault = add.Before([](auto& call) {
            call.template Arg<0>() = 1000;
            *static_cast<volatile int*>(nullptr) = 1;
        });
        auto after = add.After([](auto& call) { call.Result() = 0; });
        CHECK(CallAdd(1, 2) == 3); // what it changed before faulting is undone; nothing else of it runs
        CHECK(g_disabled);
        CHECK(CallAdd(1, 2) == 3);
    }

    // The client's function leaves by longjmp: the next calls still run every handler.
    g_disabled = false; // the fault above disabled the fake extension
    {
        auto& mul      = wxl::Intercept<MulFn, &Mul>();
        int   before   = 0, replaced = 0, after = 0;
        auto  onBefore = mul.Before([&](auto&) { ++before; });
        auto  onAfter  = mul.After([&](auto&) { ++after; });
        auto  onMul    = mul.Replace([&](auto& call) { ++replaced; return call.Original(); });
        auto  callMul  = [](int x, int y) { return reinterpret_cast<MulFn>(g_detour[4])(x, y); };
        for (int round = 0; round < 3; ++round) CallMulThatLeaves();
        CHECK(before == 3 && replaced == 3 && after == 0); // each left through the Replace's Original()
        CHECK(callMul(2, 3) == 6 && before == 4 && replaced == 4 && after == 1);
    }

    // Nested interceptors: one function's handler calls another intercepted function, each runs its own handlers,
    // and a handler calling its own function passes through.
    {
        auto& scale = wxl::Intercept<ScaleFn, &Scale>();
        int   addSeen = 0, scaleSeen = 0, selfReentry = 0;
        auto  onAdd = add.After([&](auto& call) {
            ++addSeen;
            selfReentry += CallAdd(1, 1);          // its own function: through
            call.Result() += CallScale(10, 1.0f);  // another interceptor: its handlers run
        });
        auto onScale = scale.After([&](auto& call) { ++scaleSeen; call.Result() += 1; });
        CHECK(CallAdd(1, 2) == 3 + 11 && addSeen == 1 && scaleSeen == 1 && selfReentry == 2);
        CHECK(CallAdd(1, 2) == 14 && addSeen == 2 && scaleSeen == 2);
    }

    std::printf("%d failure(s)\n", g_failures);
    return g_failures ? 1 : 0;
}
