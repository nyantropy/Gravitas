add_library(gravitas_gltf_importer STATIC
    GtsGltfModelImporter.cpp
    internal/GltfSourceReader.cpp
    internal/GltfHierarchyImporter.cpp
    internal/GltfAnimationImporter.cpp
)
target_link_libraries(gravitas_gltf_importer PUBLIC gravitas_model_import)
target_include_directories(gravitas_gltf_importer PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/internal")
target_compile_features(gravitas_gltf_importer PUBLIC cxx_std_20)
