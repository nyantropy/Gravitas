# Public physics access and collision values, without physics or transform implementation.
add_library(gravitas_physics_contracts STATIC
    ColliderShape.cpp
    IGtsPhysicsModule.cpp
    PhysicsControllerContext.cpp
    ScenePhysics.cpp
)
target_compile_features(gravitas_physics_contracts PUBLIC cxx_std_20)
target_include_directories(gravitas_physics_contracts PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/internal")
target_link_libraries(gravitas_physics_contracts PUBLIC gravitas_core)
