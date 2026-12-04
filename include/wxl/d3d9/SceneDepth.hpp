// SPDX-License-Identifier: GPL-3.0-or-later
// wxl::d3d9 scene depth: the world's depth texture (INTZ, published by the wxl.scene service) bound on a sampler for one
// draw of a content extension, and the sampler given back as the client's own caches hold it.
//
//     wxl::Service<wxl::Scene> scene;
//     wxl::d3d9::SceneDepthReading depth;
//     if (wxl::d3d9::Readable(scene.Get(), depth))
//     {
//         wxl::d3d9::BindSceneDepth(device, depth.texture);
//         // ... the draw reads the texture on wxl::d3d9::kSceneDepthSampler, and depth.row turns a raw value into yards ...
//         wxl::d3d9::GiveBackSampler(device, clientTexture, wxl::d3d9::ClientSamplerStates(engine));
//     }
//
// Why a sampler can be given back without a state block: a state block makes the runtime write the device's whole function
// table back, which takes out the core's detours on Reset and Present. The sampler is set straight on the device and
// restored by hand: its texture to the one the client's own state names, and the client's cached sampler states of that
// sampler marked unknown so that its next binding sends them again whatever this helper left.
//
// When the depth can be read: the scene binds the INTZ as the device's depth buffer from the start of the world pass to its
// end. D3D9 leaves a depth buffer that is read while it is bound undefined unless nothing writes it, so a draw reads the depth
// only when it writes no depth (a blended batch, a liquid). Readable() refuses outside that span.

#pragma once

#include <wxl/Scene.hpp>
#include <wxl/offsets/CGxDeviceD3d.hpp>

#include <windows.h>
#include <d3d9.h>

#include <cstddef>
#include <cstdint>

namespace wxl::d3d9
{
    /// The sampler the depth goes on. The client's own programs never bind it; every content extension uses the same one for
    /// the same texture and gives it back after its draw.
    inline constexpr DWORD kSceneDepthSampler = 13;

    /// The value the client's sampler state cache holds for "not known": its next binding then sends the state.
    inline constexpr uint32_t kSamplerStateUnknown = 0xFFFFFFFFu;

    /// The number of DWORDs of CGxDeviceD3d::m_deviceStates (the client's cache of sampler states).
    inline constexpr std::size_t kSamplerStateCount = 182;

    namespace detail
    {
        namespace fields = ::wxl::offsets::CGxDeviceD3d::fields;

        /// The index, in m_deviceStates, of the state `offset` names for sampler 0.
        constexpr uint32_t SamplerStateIndex(std::size_t offset)
        {
            return static_cast<uint32_t>((offset - fields::m_deviceStates) / sizeof(uint32_t));
        }
    }

    /// The entries of m_deviceStates that the client's texture binding sets for a sampler, as offsets from the sampler's
    /// number: the entry of sampler `s` is `s + kSamplerStateEntries[k]` (mag, min and mip filter, wrap U and V, anisotropy).
    inline constexpr uint32_t kSamplerStateEntries[6] = {
        detail::SamplerStateIndex(detail::fields::m_deviceStates_Ds_TssMagFilter0),
        detail::SamplerStateIndex(detail::fields::m_deviceStates_Ds_TssMinFilter0),
        detail::SamplerStateIndex(detail::fields::m_deviceStates_Ds_TssMipFilter0),
        detail::SamplerStateIndex(detail::fields::m_deviceStates_Ds_TssWrapU0),
        detail::SamplerStateIndex(detail::fields::m_deviceStates_Ds_TssWrapV0),
        detail::SamplerStateIndex(detail::fields::m_deviceStates_Ds_TssMaxAnisotropy0),
    };

    /// The client's cache of sampler states, from its device record (CGxDevice, as wxl::game::gx::RawGraphicsDevice gives
    /// it); null when there is no device.
    inline uint32_t* ClientSamplerStates(void* engine)
    {
        if (!engine) return nullptr;
        return reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(engine) + detail::fields::m_deviceStates);
    }

    /// Marks the cached sampler states of `sampler` unknown in `states` (`count` DWORDs). False, with nothing written, when
    /// `states` is null or the sampler's entries do not all lie inside it.
    inline bool ForgetSamplerStates(uint32_t* states, DWORD sampler, std::size_t count = kSamplerStateCount)
    {
        if (!states) return false;
        for (const uint32_t entry : kSamplerStateEntries)
            if (static_cast<std::size_t>(sampler) + entry >= count) return false;
        for (const uint32_t entry : kSamplerStateEntries) states[sampler + entry] = kSamplerStateUnknown;
        return true;
    }

    /// Why the depth cannot be read now.
    enum class DepthMiss : uint8_t
    {
        None,
        NoService, ///< wxl.scene is not published (the scene extension is not installed or is off)
        NotValid,  ///< the scene says the frame has no readable depth (multisampling, no INTZ, the first frame)
        NotBound,  ///< the world pass is not between its start and its end: the INTZ is not the depth buffer
    };

    inline const char* DepthMissName(DepthMiss miss)
    {
        switch (miss)
        {
        case DepthMiss::None:      return "none";
        case DepthMiss::NoService: return "no wxl.scene";
        case DepthMiss::NotValid:  return "no readable depth this frame";
        case DepthMiss::NotBound:  return "outside the world pass";
        }
        return "?";
    }

    /// What a draw needs to read the depth.
    struct SceneDepthReading
    {
        IDirect3DBaseTexture9* texture = nullptr; ///< the INTZ, not AddRef'd
        float                  row[4]  = {};      ///< see DepthRow
        uint32_t               frame   = 0;       ///< the scene's frame counter
        DepthMiss              miss    = DepthMiss::None;
    };

    /// The row that makes a raw depth value yards along the view axis: viewZ = row[0] / (raw - row[1]). The scene gives a
    /// projection as viewZ = projA / (d - projB) with d = (raw - zMin) / (zMax - zMin); row[2] and row[3] are one over the
    /// texture's width and height. Device-free.
    inline void DepthRow(float projA, float projB, float zMin, float zMax, uint32_t width, uint32_t height, float (&row)[4])
    {
        const float span = zMax - zMin;
        row[0] = projA * span;
        row[1] = zMin + projB * span;
        row[2] = width ? 1.0f / static_cast<float>(width) : 0.0f;
        row[3] = height ? 1.0f / static_cast<float>(height) : 0.0f;
    }

    /// Whether the world's depth can be read by a draw now, and if so its texture and row in `at`; `at.miss` says why not
    /// otherwise. `scene` is the wxl.scene service (Service<Scene>::Get()), null when it is not published. Readable from the
    /// start of the world pass to its first liquid pass included, where the INTZ is the bound depth buffer and complete for
    /// what the opaque world wrote.
    inline bool Readable(const wxl::Scene* scene, SceneDepthReading& at)
    {
        at = SceneDepthReading{};
        if (!scene || !scene->Table())
        {
            at.miss = DepthMiss::NoService;
            return false;
        }
        const WXL_SceneFrame frame = scene->Frame();
        if (!frame.valid || !frame.width || !frame.height || !(frame.zMax > frame.zMin))
        {
            at.miss = DepthMiss::NotValid;
            return false;
        }
        if (frame.stage != WXL_SCENE_STAGE_STARTED && frame.stage != WXL_SCENE_STAGE_OPAQUE)
        {
            at.miss = DepthMiss::NotBound;
            return false;
        }
        void* const texture = scene->DepthTexture();
        if (!texture)
        {
            at.miss = DepthMiss::NotValid;
            return false;
        }
        at.texture = static_cast<IDirect3DBaseTexture9*>(static_cast<IDirect3DTexture9*>(texture));
        DepthRow(frame.projA, frame.projB, frame.zMin, frame.zMax, frame.width, frame.height, at.row);
        at.frame = frame.frame;
        return true;
    }

    /// `depth` on `sampler`, point filtered and clamped (an INTZ texture is read with point filtering only). `Device` is
    /// IDirect3DDevice9 (a test passes a recording stand-in). False, with nothing bound, when the device or the texture is
    /// null.
    template <class Device>
    bool BindSceneDepth(Device* device, IDirect3DBaseTexture9* depth, DWORD sampler = kSceneDepthSampler)
    {
        if (!device || !depth) return false;
        device->SetTexture(sampler, depth);
        device->SetSamplerState(sampler, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
        device->SetSamplerState(sampler, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
        device->SetSamplerState(sampler, D3DSAMP_MINFILTER, D3DTEXF_POINT);
        device->SetSamplerState(sampler, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
        device->SetSamplerState(sampler, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
        return true;
    }

    /// `sampler` given back after the draw: the texture the client's own state says is bound there (`clientTexture`, its D3D9
    /// texture, or null when the slot is empty or the client's texture waits to be made again after a Reset), and the client's
    /// cached sampler states of it marked unknown in `states` (ClientSamplerStates). The texture is restored whether or not
    /// `states` is known; the return value tells whether the cache was marked.
    template <class Device>
    bool GiveBackSampler(Device* device, IDirect3DBaseTexture9* clientTexture, uint32_t* states,
                         DWORD sampler = kSceneDepthSampler)
    {
        if (!device) return false;
        device->SetTexture(sampler, clientTexture);
        return ForgetSamplerStates(states, sampler);
    }
}
