file(GLOB_RECURSE TOOLS_SOURCES
    CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
)

list(FILTER TOOLS_SOURCES EXCLUDE REGEX "/assets/manifest/")
list(FILTER TOOLS_SOURCES EXCLUDE REGEX "/contracts/")
add_library(gravitas_tools STATIC ${TOOLS_SOURCES})

target_compile_features(gravitas_tools PUBLIC cxx_std_20)

if(MSVC)
    target_compile_options(gravitas_tools PRIVATE /W4 /WX- /utf-8)
else()
    target_compile_options(gravitas_tools PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()

# Tool control is engine-private; consumers use the separate contracts target.
add_library(gravitas_tools_runtime_access INTERFACE)
target_include_directories(gravitas_tools_runtime_access INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/runtime")
target_include_directories(gravitas_tools PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/input"
    "${CMAKE_CURRENT_SOURCE_DIR}/core"
    "${CMAKE_CURRENT_SOURCE_DIR}/ui"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets"
    "${CMAKE_CURRENT_SOURCE_DIR}/particles"
    "${CMAKE_CURRENT_SOURCE_DIR}/selection"
    "${CMAKE_CURRENT_SOURCE_DIR}/debugdraw"
    "${CMAKE_CURRENT_SOURCE_DIR}/gizmos"
    "${CMAKE_CURRENT_SOURCE_DIR}/cameras"
    "${CMAKE_CURRENT_SOURCE_DIR}/workspace"
    "${CMAKE_CURRENT_SOURCE_DIR}/runtime"
)

target_link_libraries(gravitas_tools PUBLIC
    gravitas_tool_asset_manifest
    gravitas_tool_contracts
    gravitas_core
    gravitas_transform
    gravitas_rendering
    gravitas_debugdraw
    PRIVATE gravitas_physics
)

target_link_libraries(gravitas_tools PRIVATE gravitas_material_runtime_access)

target_link_libraries(gravitas_tools PRIVATE gravitas_rendering_backend_access)

target_link_libraries(gravitas_tools PRIVATE gravitas_debugdraw_access)

target_link_libraries(gravitas_tools PRIVATE gravitas_tool_asset_manifest_access)
