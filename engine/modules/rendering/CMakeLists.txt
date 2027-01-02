include("${GTS_ENGINE_ROOT}/cmake/GravitasGlfw.cmake")

# Backend integration is an engine-private include boundary.
add_library(gravitas_rendering_backend_access INTERFACE)
target_include_directories(gravitas_rendering_backend_access INTERFACE
    # Renderer realization and extraction stay inside engine consumers.
    "${CMAKE_CURRENT_SOURCE_DIR}/ecssetup/camera/components/internal"
    "${CMAKE_CURRENT_SOURCE_DIR}/ecssetup/camera/input"
    "${CMAKE_CURRENT_SOURCE_DIR}/ecssetup/camera/systems"
    "${CMAKE_CURRENT_SOURCE_DIR}/ecssetup/extraction"
    "${CMAKE_CURRENT_SOURCE_DIR}/ecssetup/extraction/frustumcull"
    "${CMAKE_CURRENT_SOURCE_DIR}/ecssetup/geometry/components/internal"
    "${CMAKE_CURRENT_SOURCE_DIR}/ecssetup/geometry/systems"
    "${CMAKE_CURRENT_SOURCE_DIR}/ecssetup/lighting/systems"
    "${CMAKE_CURRENT_SOURCE_DIR}/ecssetup/internal"
    "${CMAKE_CURRENT_SOURCE_DIR}/scene/internal"
    "${CMAKE_CURRENT_SOURCE_DIR}/ecssetup/particles/extraction"
    # Engine-owned rendering runtime integration
    "${CMAKE_CURRENT_SOURCE_DIR}/runtime"
    # Abstract interfaces (IGtsGraphicsModule, IResourceProvider)
    "${CMAKE_CURRENT_SOURCE_DIR}/core/interface"
    # Editor/tool preview render packets
    "${CMAKE_CURRENT_SOURCE_DIR}/core/preview"
    # Windowing
    "${CMAKE_CURRENT_SOURCE_DIR}/core/windowing/glfwWindow"
    "${CMAKE_CURRENT_SOURCE_DIR}/core/windowing/windowmanager"
    "${CMAKE_CURRENT_SOURCE_DIR}/core/windowing/output/internal"
    "${CMAKE_CURRENT_SOURCE_DIR}/core/lighting/internal"
)

# Add selected backend targets.
if(GTS_ENABLE_VULKAN_BACKEND)
    add_subdirectory(backend/vulkan)
endif()

# ── gravitas_rendering ─────────────────────────────────────────────────────────
# ECS rendering layer + windowing (GLFW window management).
# core/ and ecssetup/ are entirely owned by this target — GLOB_RECURSE is safe.
# Material sources are now excluded: gravitas_material_frontend owns that capability.
# CPU asset import/loading/cooking implementations are owned by assets targets.
file(GLOB_RECURSE RENDERING_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/core/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/ecssetup/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/runtime/*.cpp"
)
list(FILTER RENDERING_SOURCES EXCLUDE REGEX "/core/material/")
# Compiled configuration operations belong to the lightweight window target.
list(FILTER RENDERING_SOURCES EXCLUDE REGEX "/core/init/(GraphicsSettings|RenderSettings|GraphicsRuntimeState)\\.cpp$")
list(APPEND RENDERING_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/scene/clipping/HeightClip.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/scene/RendererSceneFeature.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/scene/internal/RendererCameraSceneFeature.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/scene/internal/RendererGeometrySceneFeature.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/scene/internal/RendererParticleSceneFeature.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/stb_image_write_impl.cpp"
)
add_library(gravitas_rendering STATIC ${RENDERING_SOURCES})

target_compile_features(gravitas_rendering PUBLIC cxx_std_20)

gravitas_enable_warnings(gravitas_rendering)

target_include_directories(gravitas_rendering PUBLIC

    # Font loader utilities (BitmapFont, BitmapFontLoader, GlyphLayoutEngine)
    "${CMAKE_CURRENT_SOURCE_DIR}/core/fontloader"

    # Graphics config / init headers
    "${CMAKE_CURRENT_SOURCE_DIR}/core/lighting"

    # Render viewport contract
    "${CMAKE_CURRENT_SOURCE_DIR}/core/viewport"

    # Render pass visibility controls
    "${CMAKE_CURRENT_SOURCE_DIR}/core/visibility"

    # Scene-level renderer feature installer
    "${CMAKE_CURRENT_SOURCE_DIR}/scene"

    # Engine runtime integration
    # The runtime directory is private through gravitas_rendering_backend_access.

    # ECS rendering components and systems
    # Only authoring components are public; systems use private integration above.
    "${CMAKE_CURRENT_SOURCE_DIR}/ecssetup/camera/components"
    "${CMAKE_CURRENT_SOURCE_DIR}/ecssetup/extraction/frustumcull/components"
    "${CMAKE_CURRENT_SOURCE_DIR}/ecssetup/geometry/components"
    "${CMAKE_CURRENT_SOURCE_DIR}/ecssetup/lighting/components"
    "${CMAKE_CURRENT_SOURCE_DIR}/ecssetup/particles/assets"
    "${CMAKE_CURRENT_SOURCE_DIR}/ecssetup/particles/components"

    # Engine UI system + renderer-side UI extraction
    "${CMAKE_CURRENT_SOURCE_DIR}/core/ui"

)

target_link_libraries(gravitas_rendering PUBLIC
    gravitas_core
    gravitas_rendering_window_contracts
    gravitas_ui
    gravitas_rendering_contracts
    gravitas_rendering_command_contracts
    gravitas_rendering_controller_contracts
    gravitas_profiling
    gravitas_transform
    PUBLIC gravitas_model_domain gravitas_cooked_assets gravitas_image_decode
    PRIVATE gravitas_physics_contracts
)

if(TARGET gravitas_vulkan_backend)
    target_link_libraries(gravitas_vulkan_backend PRIVATE
        gravitas_rendering
    )
endif()

target_link_libraries(gravitas_rendering PUBLIC gravitas_model_frontend PRIVATE gravitas_model_extraction)

target_link_libraries(gravitas_rendering PUBLIC gravitas_rendering_execution_contracts)

target_include_directories(gravitas_rendering PRIVATE "${GTS_ENGINE_ROOT}/external/stb")

target_link_libraries(gravitas_rendering PRIVATE gravitas_material_runtime_access gravitas_world_storage gravitas_asset_manifest)

target_link_libraries(gravitas_rendering PRIVATE gravitas_rendering_request_completion)

target_link_libraries(gravitas_rendering PRIVATE glfw gravitas_rendering_backend_access)

target_include_directories(gravitas_rendering PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/core/ui/internal"
    "${CMAKE_CURRENT_SOURCE_DIR}/ecssetup/particles/internal"
    "${CMAKE_CURRENT_SOURCE_DIR}/ecssetup/particles/systems"
)

target_link_libraries(gravitas_rendering PRIVATE gravitas_profiling_access)

add_library(gravitas_visual_assets STATIC visuals/VisualAsset.cpp)
target_compile_features(gravitas_visual_assets PUBLIC cxx_std_20)
gravitas_enable_warnings(gravitas_visual_assets)
target_include_directories(gravitas_visual_assets PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/visuals")
target_link_libraries(gravitas_visual_assets PUBLIC gravitas_rendering gravitas_asset_manifest
    PRIVATE gravitas_material_runtime_access gravitas_cooked_assets)
