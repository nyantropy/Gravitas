add_library(gravitas_hierarchy_assets STATIC
    GtsAnimationHierarchy.cpp
    GtsHierarchyCompatibility.cpp
    GtsHierarchyValidation.cpp
)
target_link_libraries(gravitas_hierarchy_assets PUBLIC gravitas_core PRIVATE gravitas_model_validation_math)
target_include_directories(gravitas_hierarchy_assets PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(gravitas_hierarchy_assets PUBLIC cxx_std_20)
