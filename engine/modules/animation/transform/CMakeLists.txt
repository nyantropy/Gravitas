add_library(gravitas_transform_animation STATIC
    AnimationSceneFeature.cpp
    TransformAnimationComponent.cpp
    internal/TransformAnimationSystem.cpp
)
target_compile_features(gravitas_transform_animation PUBLIC cxx_std_20)
target_include_directories(gravitas_transform_animation PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/internal")
target_link_libraries(gravitas_transform_animation PUBLIC gravitas_transform)
