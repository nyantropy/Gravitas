file(GLOB_RECURSE TOOLS_SOURCES
    CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
)

list(FILTER TOOLS_SOURCES EXCLUDE REGEX "/contracts/")
add_library(gravitas_tools STATIC ${TOOLS_SOURCES})

target_compile_features(gravitas_tools PUBLIC cxx_std_20)

gravitas_enable_warnings(gravitas_tools)

# Tool control is engine-private; consumers use the separate contracts target.
add_library(gravitas_tools_runtime_access INTERFACE)
target_include_directories(gravitas_tools_runtime_access INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/runtime")
target_include_directories(gravitas_tools PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/workingplanes"
    "${CMAKE_CURRENT_SOURCE_DIR}/viewportslicing"
    "${CMAKE_CURRENT_SOURCE_DIR}/gridediting"
    "${CMAKE_CURRENT_SOURCE_DIR}/preview"
    "${CMAKE_CURRENT_SOURCE_DIR}/water"
    "${CMAKE_CURRENT_SOURCE_DIR}/input"
    "${CMAKE_CURRENT_SOURCE_DIR}/core"
    "${CMAKE_CURRENT_SOURCE_DIR}/ui"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets"
    "${CMAKE_CURRENT_SOURCE_DIR}/dialogue"
    "${CMAKE_CURRENT_SOURCE_DIR}/particles"
    "${CMAKE_CURRENT_SOURCE_DIR}/selection"
    "${CMAKE_CURRENT_SOURCE_DIR}/debugdraw"
    "${CMAKE_CURRENT_SOURCE_DIR}/gizmos"
    "${CMAKE_CURRENT_SOURCE_DIR}/cameras"
    "${CMAKE_CURRENT_SOURCE_DIR}/workspace"
    "${CMAKE_CURRENT_SOURCE_DIR}/runtime"
)

target_link_libraries(gravitas_tools PRIVATE gravitas_model_cooking gravitas_gltf_importer)
target_link_libraries(gravitas_tools PUBLIC
    gravitas_asset_manifest
    gravitas_tool_contracts
    gravitas_core
    gravitas_transform
    gravitas_rendering
    gravitas_debugdraw
    PRIVATE gravitas_cooked_assets gravitas_physics gravitas_cloth gravitas_visual_assets gravitas_composition gravitas_dialogue gravitas_visualnovel
)

target_link_libraries(gravitas_tools PRIVATE gravitas_material_runtime_access)

target_link_libraries(gravitas_tools PRIVATE gravitas_rendering_backend_access)

target_link_libraries(gravitas_tools PRIVATE gravitas_debugdraw_access)
