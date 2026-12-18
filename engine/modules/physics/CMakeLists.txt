add_library(gravitas_physics STATIC
    diagnostics/PhysicsDiagnostics.cpp
    internal/PhysicsSystem.cpp
    internal/PhysicsWorld.cpp
    scene/PhysicsSceneFeature.cpp
)
target_compile_features(gravitas_physics PUBLIC cxx_std_20)

if(MSVC)
    target_compile_options(gravitas_physics PRIVATE /W4 /WX- /utf-8)
else()
    target_compile_options(gravitas_physics PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()

target_include_directories(gravitas_physics PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/components"
    "${CMAKE_CURRENT_SOURCE_DIR}/diagnostics"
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
