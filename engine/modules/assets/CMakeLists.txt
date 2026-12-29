# Shared CPU asset infrastructure. Model phases live in modules/model.
add_library(gravitas_asset_contracts STATIC
    geometry/MeshGeometryProcessor.cpp
    material/MaterialInstanceHandle.cpp
    material/Appearance.cpp
    material/TextureSampler.cpp
)
target_compile_features(gravitas_asset_contracts PUBLIC cxx_std_20)
target_include_directories(gravitas_asset_contracts PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/geometry"
    "${CMAKE_CURRENT_SOURCE_DIR}/material"
)
target_link_libraries(gravitas_asset_contracts PUBLIC gravitas_core)

add_subdirectory(importer)
add_subdirectory(serialization)
add_subdirectory(manifest)
add_subdirectory(loading/mesh)
add_subdirectory(cooking)
