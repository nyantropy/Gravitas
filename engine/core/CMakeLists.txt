# ── gravitas_core ──────────────────────────────────────────────────────────────
# Foundational ECS, input, scenes, commands/events, JSON, math, paths, time and utilities.
# No Vulkan, no GLFW.
file(GLOB_RECURSE CORE_SOURCES
    CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
)
list(FILTER CORE_SOURCES EXCLUDE REGEX "/internal/command/")
add_library(gravitas_core STATIC ${CORE_SOURCES})

add_library(gravitas_world_storage INTERFACE)
target_include_directories(gravitas_world_storage INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/internal/world")
target_link_libraries(gravitas_world_storage INTERFACE gravitas_core)

# Only engine consumers opt into queue access; application links remain enqueue-only.
add_library(gravitas_command_consumer STATIC internal/command/GtsCommandConsumer.cpp)
target_include_directories(gravitas_command_consumer PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/internal/command")
target_link_libraries(gravitas_command_consumer PUBLIC gravitas_core)

target_compile_features(gravitas_core PUBLIC cxx_std_20)

gravitas_enable_warnings(gravitas_core)

# GRAVITAS_ENGINE_ROOT / RESOURCES macros (used by EnginePaths.h)
target_compile_definitions(gravitas_core PUBLIC
    GRAVITAS_ENGINE_ROOT="${GTS_ENGINE_ROOT}"
    GRAVITAS_ENGINE_RESOURCES="${GTS_ENGINE_ROOT}/resources"
)

target_include_directories(gravitas_core PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/internal/command")

target_include_directories(gravitas_core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/json"
    # Core root is private. Export only the individual leaves.
    "${CMAKE_CURRENT_SOURCE_DIR}/types"

    # Command buffer
    "${CMAKE_CURRENT_SOURCE_DIR}/command"

    # Engine module lifecycle contracts
    "${CMAKE_CURRENT_SOURCE_DIR}/module"

    # ECS framework
    "${CMAKE_CURRENT_SOURCE_DIR}/ecs/execution"
    "${CMAKE_CURRENT_SOURCE_DIR}/ecs/world"
    "${CMAKE_CURRENT_SOURCE_DIR}/ecs/systems"
    "${CMAKE_CURRENT_SOURCE_DIR}/ecs/context"
    # Event system
    "${CMAKE_CURRENT_SOURCE_DIR}/event"

    # Input
    "${CMAKE_CURRENT_SOURCE_DIR}/input/raw"
    "${CMAKE_CURRENT_SOURCE_DIR}/input/binding"
    "${CMAKE_CURRENT_SOURCE_DIR}/input/source"
    "${CMAKE_CURRENT_SOURCE_DIR}/input/snapshot"

    # Engine/project paths and centralized math configuration
    "${CMAKE_CURRENT_SOURCE_DIR}/paths"
    "${CMAKE_CURRENT_SOURCE_DIR}/math"

    # Scene management
    "${CMAKE_CURRENT_SOURCE_DIR}/scene/manager"
    "${CMAKE_CURRENT_SOURCE_DIR}/scene/data"

    # Time
    "${CMAKE_CURRENT_SOURCE_DIR}/time"

    # Threading
    "${CMAKE_CURRENT_SOURCE_DIR}/threading"

    # Shared easing/interpolation primitives used by UI animation and VN runtime
    "${CMAKE_CURRENT_SOURCE_DIR}/tween"

    # Bundled GLM (GlmConfig.h uses #include <glm.hpp>)
    "${GTS_ENGINE_ROOT}/external/glm/glm"
)
