add_executable(assetc
    assetc.cpp
    AssetCompilerUsage.cpp
)

target_compile_features(assetc PRIVATE cxx_std_20)

target_link_libraries(assetc PRIVATE
    gravitas_model_cooking
    gravitas_composition_io
    gravitas_asset_manifest
)
