#pragma once

#include <cstdint>
#include <string>

#include "EnginePaths.h"

class GraphicsConstants
{
    public:
    static constexpr uint32_t MAX_FRAMES_IN_FLIGHT   = 2;
    static constexpr uint32_t MAX_RENDERABLE_OBJECTS = 65536;

    static constexpr const char* V_SHADER_PATH_CSTR     = GRAVITAS_ENGINE_ROOT "/shaders/scene/static.vert.spv";
    static constexpr const char* F_SHADER_PATH_CSTR     = GRAVITAS_ENGINE_ROOT "/shaders/scene/unlit.frag.spv";
    static constexpr const char* PBR_F_SHADER_PATH_CSTR = GRAVITAS_ENGINE_ROOT "/shaders/scene/surface.frag.spv";

    static constexpr const char* WATER_V_SHADER_PATH = GRAVITAS_ENGINE_ROOT "/shaders/scene/water/water.vert.spv";
    static constexpr const char* WATER_F_SHADER_PATH = GRAVITAS_ENGINE_ROOT "/shaders/scene/water/water.frag.spv";

    static const std::string V_SHADER_PATH;
    static const std::string F_SHADER_PATH;
    static const std::string PBR_F_SHADER_PATH;

    static constexpr const char* UI_V_SHADER_PATH_CSTR = GRAVITAS_ENGINE_ROOT "/shaders/ui/ui.vert.spv";
    static constexpr const char* UI_F_SHADER_PATH_CSTR = GRAVITAS_ENGINE_ROOT "/shaders/ui/ui.frag.spv";

    static const std::string UI_V_SHADER_PATH;
    static const std::string UI_F_SHADER_PATH;

    static constexpr const char* PARTICLE_V_SHADER_PATH_CSTR = GRAVITAS_ENGINE_ROOT "/shaders/particles/billboard.vert.spv";
    static constexpr const char* PARTICLE_F_SHADER_PATH_CSTR = GRAVITAS_ENGINE_ROOT "/shaders/particles/billboard.frag.spv";
    static constexpr const char* PARTICLE_MESH_V_SHADER_PATH_CSTR =
        GRAVITAS_ENGINE_ROOT "/shaders/particles/mesh.vert.spv";
    static constexpr const char* PARTICLE_MESH_F_SHADER_PATH_CSTR =
        GRAVITAS_ENGINE_ROOT "/shaders/particles/mesh.frag.spv";

    static const std::string PARTICLE_V_SHADER_PATH;
    static const std::string PARTICLE_F_SHADER_PATH;
    static const std::string PARTICLE_MESH_V_SHADER_PATH;
    static const std::string PARTICLE_MESH_F_SHADER_PATH;

    static constexpr const char* POINT_LIGHT_GRID_PATH = GRAVITAS_ENGINE_ROOT "/shaders/lighting/point_light_grid.comp.spv";
    static constexpr const char* SKINNED_V_SHADER_PATH = GRAVITAS_ENGINE_ROOT "/shaders/scene/skinned.vert.spv";
    static constexpr const char* SKINNED_SHADOW_V_SHADER_PATH = GRAVITAS_ENGINE_ROOT "/shaders/shadow/skinned.vert.spv";
    static constexpr const char* SHADOW_V_SHADER_PATH       = GRAVITAS_ENGINE_ROOT "/shaders/shadow/static.vert.spv";
    static constexpr const char* BLOOM_F_SHADER_PATH        = GRAVITAS_ENGINE_ROOT "/shaders/scene_output/bloom.frag.spv";
    static constexpr const char* UPSCALE_V_SHADER_PATH_CSTR = GRAVITAS_ENGINE_ROOT "/shaders/scene_output/fullscreen.vert.spv";
    static constexpr const char* UPSCALE_F_SHADER_PATH_CSTR = GRAVITAS_ENGINE_ROOT "/shaders/scene_output/composite.frag.spv";

    static const std::string UPSCALE_V_SHADER_PATH;
    static const std::string UPSCALE_F_SHADER_PATH;

    static constexpr const char* ENGINE_RESOURCES_CSTR = EnginePaths::ENGINE_RESOURCES_CSTR;
    static const std::string     ENGINE_RESOURCES;
};
