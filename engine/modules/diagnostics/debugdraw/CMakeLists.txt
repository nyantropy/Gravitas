add_library(gravitas_debugdraw STATIC
    components/DebugDrawQueueComponent.cpp
    internal/DebugDrawBatchPrimitives.cpp
    primitives/DebugDrawPrimitives.cpp
    scene/DebugDrawSceneFeature.cpp
    systems/DebugDrawSystem.cpp
)
add_library(gravitas_debugdraw_access INTERFACE)
target_include_directories(gravitas_debugdraw_access INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/components"
    "${CMAKE_CURRENT_SOURCE_DIR}/systems"
    "${CMAKE_CURRENT_SOURCE_DIR}/internal"
)

target_compile_features(gravitas_debugdraw PUBLIC cxx_std_20)

target_include_directories(gravitas_debugdraw PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/primitives"
    "${CMAKE_CURRENT_SOURCE_DIR}/scene"
)

target_link_libraries(gravitas_debugdraw PUBLIC
    gravitas_core
    gravitas_transform
    gravitas_rendering
)

target_link_libraries(gravitas_debugdraw PRIVATE gravitas_material_runtime_access)

target_link_libraries(gravitas_debugdraw PRIVATE gravitas_rendering_backend_access)

target_link_libraries(gravitas_debugdraw PRIVATE gravitas_debugdraw_access)
