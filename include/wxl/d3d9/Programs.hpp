// SPDX-License-Identifier: GPL-3.0-or-later
// wxl::d3d9::CompileProgram: HLSL text to Direct3D 9 shader bytecode at run time, through d3dcompiler_47.dll, which is
// loaded with LoadLibraryW and GetProcAddress: nothing to link, and the extension loads without it.
//
//     const wxl::d3d9::Program program = wxl::d3d9::CompileProgram(source, "main", "ps_3_0");
//     if (!program) Log::Warn("compile failed: {}", program.error);
//     else device->CreatePixelShader(program.Code(), &shader);

#pragma once

#include <windows.h>
#include <d3dcommon.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace wxl::d3d9
{
    /// One preprocessor definition: `value` may be null (defined, empty).
    struct Macro
    {
        const char* name;
        const char* value;
    };

    /// What a compile produced: the bytecode, or the compiler's text.
    struct Program
    {
        std::vector<DWORD> bytecode; ///< what CreateVertexShader and CreatePixelShader take; empty on failure
        std::string        error;    ///< why it failed: the compiler's messages, or why the compiler is unavailable

        bool         Ok() const { return !bytecode.empty(); }
        explicit     operator bool() const { return Ok(); }
        const DWORD* Code() const { return bytecode.data(); }
    };

    /// D3DCOMPILE_* flags, the values of d3dcompiler.h.
    namespace compile
    {
        inline constexpr UINT kDebug              = 1u << 0;
        inline constexpr UINT kSkipValidation     = 1u << 1;
        inline constexpr UINT kSkipOptimization   = 1u << 2;
        inline constexpr UINT kEnableStrictness   = 1u << 11;
        inline constexpr UINT kOptimizationLevel3 = 1u << 15;
        inline constexpr UINT kWarningsAreErrors  = 1u << 18;
    }

    namespace detail
    {
        using CompileFn = HRESULT(WINAPI*)(LPCVOID source, SIZE_T size, LPCSTR sourceName, const D3D_SHADER_MACRO* defines,
                                           ID3DInclude* include, LPCSTR entry, LPCSTR target, UINT flags1, UINT flags2,
                                           ID3DBlob** code, ID3DBlob** errors);

        /// d3dcompiler_47.dll's D3DCompile, found once and kept for the life of the process.
        struct Compiler
        {
            CompileFn function = nullptr;
            DWORD     failure  = 0; ///< GetLastError of the load or the lookup, when there is no function
        };

        inline const Compiler& TheCompiler()
        {
            static const Compiler compiler = [] {
                Compiler found;
                const HMODULE module = LoadLibraryW(L"d3dcompiler_47.dll");
                if (!module)
                {
                    found.failure = GetLastError();
                    return found;
                }
                const FARPROC proc = GetProcAddress(module, "D3DCompile");
                if (!proc)
                {
                    found.failure = GetLastError();
                    return found;
                }
                found.function = reinterpret_cast<CompileFn>(reinterpret_cast<void*>(proc));
                return found;
            }();
            return compiler;
        }

        /// The bytes of a blob as text; the blob is released.
        inline std::string TakeText(ID3DBlob* blob)
        {
            if (!blob) return {};
            std::string text(static_cast<const char*>(blob->GetBufferPointer()), blob->GetBufferSize());
            blob->Release();
            while (!text.empty() && (text.back() == '\0' || text.back() == '\n' || text.back() == '\r')) text.pop_back();
            return text;
        }
    }

    /// Whether d3dcompiler_47.dll loads and has D3DCompile.
    inline bool CompilerAvailable()
    {
        return detail::TheCompiler().function != nullptr;
    }

    /// Compiles `source` (HLSL) from `entry` to `profile` ("vs_3_0", "ps_3_0"...), with `macros` defined. `name` tags the
    /// compiler's messages (a file name); `flags` are compile:: values. Callable from any thread.
    inline Program CompileProgram(std::string_view source, const char* entry, const char* profile,
                                  std::span<const Macro> macros = {}, const char* name = nullptr,
                                  UINT flags = compile::kOptimizationLevel3)
    {
        Program      result;
        const auto&  compiler = detail::TheCompiler();
        if (!compiler.function)
        {
            result.error = "d3dcompiler_47.dll is not available (error " + std::to_string(compiler.failure) + ")";
            return result;
        }

        std::vector<D3D_SHADER_MACRO> defines;
        defines.reserve(macros.size() + 1);
        for (const Macro& macro : macros) defines.push_back({ macro.name, macro.value ? macro.value : "" });
        defines.push_back({ nullptr, nullptr });

        ID3DBlob*     code   = nullptr;
        ID3DBlob*     errors = nullptr;
        const HRESULT status = compiler.function(source.data(), source.size(), name, defines.data(), nullptr, entry, profile,
                                                 flags, 0, &code, &errors);
        std::string   text   = detail::TakeText(errors);
        if (FAILED(status) || !code)
        {
            if (code) code->Release();
            result.error = text.empty() ? "D3DCompile failed (HRESULT " + std::to_string(static_cast<unsigned long>(status)) + ")"
                                        : std::move(text);
            return result;
        }

        const std::size_t words = code->GetBufferSize() / sizeof(DWORD);
        result.bytecode.assign(static_cast<const DWORD*>(code->GetBufferPointer()),
                               static_cast<const DWORD*>(code->GetBufferPointer()) + words);
        code->Release();
        if (result.bytecode.empty()) result.error = "D3DCompile produced no bytecode";
        return result;
    }
}
