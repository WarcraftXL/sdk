// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cstdint>

#include "wxl/game/Binding.hpp"
#include "wxl/offsets/CGWorldFrame.hpp"
#include "wxl/offsets/CSimpleCamera.hpp"
#include "wxl/offsets/CWorldScene.hpp"
#include "wxl/offsets/free/C.hpp"
#include "wxl/offsets/free/D.hpp"

/// The world view, projection and camera position. Matrices are row-major float[16], D3D row-vector,
/// left-handed; the returned pointers alias engine globals.
namespace wxl::game::camera
{
    namespace off = wxl::offsets;

    /// The field of view GetFov answers without a camera: 70 degrees.
    constexpr float kDefaultFovRad = 1.2217f;

    inline const float* GetView()       { return reinterpret_cast<const float*>(off::CWorldScene::viewMatrix); }
    inline const float* GetProjection() { return reinterpret_cast<const float*>(off::CWorldScene::projMatrix); }
    /// View * Projection.
    inline const float* GetViewProj()   { return reinterpret_cast<const float*>(off::CWorldScene::s_viewProjMatrix); }

    inline void GetPosition(float out[3])
    {
        const float* p = reinterpret_cast<const float*>(off::CWorldScene::s_camPos);
        out[0] = p[0]; out[1] = p[1]; out[2] = p[2];
    }

    /// The active camera the world render reads its field of view from, or null.
    inline void* GetActiveCamera()
    {
        return Native<off::CGWorldFrame::GetActiveCameraFn>(off::CGWorldFrame::GetActiveCamera)();
    }

    /// Field of view in radians; about 70 degrees when camera is null.
    inline float GetFov(void* camera)
    {
        return camera
            ? At<float>(camera, off::CSimpleCamera::fields::m_fov)
            : kDefaultFovRad;
    }

    // The setters below are overwritten every frame in world; they aim the scene on the glue screens.
    // Projection: index 0 = X scale, 5 = Y scale, 10 = Z scale, 11 = 1, 14 = Z bias.

    inline void SetView(const float m[16])
    { for (int i = 0; i < kMatrixFloats; ++i) reinterpret_cast<float*>(off::CWorldScene::viewMatrix)[i] = m[i]; }

    inline void SetProjection(const float m[16])
    { for (int i = 0; i < kMatrixFloats; ++i) reinterpret_cast<float*>(off::CWorldScene::projMatrix)[i] = m[i]; }

    /// m must equal View * Projection, or culling disagrees with the draw.
    inline void SetViewProj(const float m[16])
    { for (int i = 0; i < kMatrixFloats; ++i) reinterpret_cast<float*>(off::CWorldScene::s_viewProjMatrix)[i] = m[i]; }

    inline void SetPosition(const float pos[3])
    {
        float* p = reinterpret_cast<float*>(off::CWorldScene::s_camPos);
        p[0] = pos[0]; p[1] = pos[1]; p[2] = pos[2];
    }

    /// Builds the world's view and projection once per frame from an eye and a target; detour it to move
    /// the camera in world.
    constexpr uintptr_t kBuildMatricesSeam = off::CWorldScene::Update;

    /// (eye, target), both float[3] in world coordinates.
    using BuildMatricesFn = void(__cdecl*)(const float eye[3], const float target[3]);

    /// kBuildMatricesSeam's name for HookAttachByName.
    inline constexpr char kBuildMatricesPoint[] = "CWorldScene::Update";

    /// Sets the full vertical field of view in radians; null is ignored. In world it holds for this frame only.
    inline void SetFov(void* camera, float fovRad)
    {
        if (camera) At<float>(camera, off::CSimpleCamera::fields::m_fov) = fovRad;
    }

    // A camera keeps its position and the point it looks at in managed coordinate slots, read and
    // written through the engine rather than as fields. During a cinematic the M2's camera spline
    // drives both; a slot in manual mode (a camera on a model attachment, such as a vehicle seat)
    // takes a write. Neither call reports success: read the slot back to know.

    /// The slot of the camera's position.
    constexpr uint32_t kCoordPosition = 7;
    /// The slot of the point the camera looks at.
    constexpr uint32_t kCoordTarget = 8;

    /// Reads a slot of camera (GetActiveCamera) into out; out is left as is when the slot holds no vector.
    inline void GetCoord(void* camera, uint32_t index, float out[3])
    {
        using GetCoordFn = void(__cdecl*)(void* object, uint32_t index, float* out);
        if (camera) Native<GetCoordFn>(off::DataMgrGetCoord)(camera, index, out);
    }

    /// Writes a slot of camera; only a slot in manual mode takes it.
    inline void SetCoord(void* camera, uint32_t index, const float vec[3])
    {
        if (camera) Native<off::CameraSetCoordFn>(off::CameraSetCoord)(camera, index, const_cast<float*>(vec), 0);
    }

    /// A camera the world renderer accepts; Aim points it at the engine's own method table.
    using Camera = off::layout::CSimpleCamera;

    /// Fills every field of cam; the vectors are unit length, fovRad the full vertical field of view.
    inline void Aim(Camera& cam, const float pos[3], const float forward[3],
                    const float right[3], const float up[3], float fovRad)
    {
        cam.vfptr = reinterpret_cast<const void*>(off::CSimpleCamera::vftable);
        for (int i = 0; i < 3; ++i)
        {
            cam.m_position[i] = pos[i];
            cam.m_facing[i]     = forward[i];
            cam.m_facing[3 + i] = right[i];
            cam.m_facing[6 + i] = up[i];
        }
        cam.m_fov = fovRad;
    }
}
