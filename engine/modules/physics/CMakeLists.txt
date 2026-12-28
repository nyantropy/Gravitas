add_library(gravitas_cloth STATIC
    cloth/ClothComponent.cpp
    cloth/internal/ClothFrame.cpp
    cloth/internal/ClothPattern.cpp
    cloth/internal/ClothLayer.cpp
)
target_compile_features(gravitas_cloth PUBLIC cxx_std_20)
gravitas_enable_warnings(gravitas_cloth)
target_include_directories(gravitas_cloth PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/cloth"
    PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/internal"
    "${CMAKE_CURRENT_SOURCE_DIR}/cloth/internal"
    "${CMAKE_CURRENT_SOURCE_DIR}/contracts/internal"
)
target_link_libraries(gravitas_cloth PUBLIC gravitas_model_contracts
    PRIVATE gravitas_model_world gravitas_transform gravitas_physics)

add_library(gravitas_physics STATIC
    diagnostics/PhysicsDiagnostics.cpp
    internal/CapsuleSweep.cpp
    internal/ClosestPoints.cpp
    internal/KinematicWalking.cpp
    internal/MeshPlacement.cpp
    internal/MeshTriangle.cpp
    internal/PhysicsSystem.cpp
    internal/PhysicsWorld.cpp
    internal/ResolvedColliderShape.cpp
    internal/WalkerTerrain.cpp
    queries/ColliderContact.cpp
    queries/PhysicsRaycast.cpp
    queries/TriggerCrossing.cpp
    scene/PhysicsSceneFeature.cpp
)
target_compile_features(gravitas_physics PUBLIC cxx_std_20)

gravitas_enable_warnings(gravitas_physics)

target_include_directories(gravitas_physics PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/diagnostics"
    "${CMAKE_CURRENT_SOURCE_DIR}/queries"
    "${CMAKE_CURRENT_SOURCE_DIR}/scene"
    PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/internal"
    "${CMAKE_CURRENT_SOURCE_DIR}/contracts/internal"
)

target_link_libraries(gravitas_physics PUBLIC
    gravitas_core
    gravitas_physics_contracts
    PRIVATE
    gravitas_transform
)
