add_library(gravitas_cooked_assets STATIC
    AssetSerializers.cpp
    AssetTypes.cpp
    MeshAssetGeometry.cpp
    ../loading/RuntimeAssetPolicy.cpp
    ../internal/serialization/CookedAssetEncoding.cpp
)
target_link_libraries(gravitas_cooked_assets PUBLIC gravitas_asset_contracts)
target_include_directories(gravitas_cooked_assets PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/../loading"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../internal/serialization")
target_compile_features(gravitas_cooked_assets PUBLIC cxx_std_20)

add_library(gravitas_asset_encoding INTERFACE)
target_include_directories(gravitas_asset_encoding INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/../internal/serialization")
target_link_libraries(gravitas_asset_encoding INTERFACE gravitas_cooked_assets)
