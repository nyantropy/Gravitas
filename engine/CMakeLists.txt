option(GTS_ENABLE_RENDERING "Build the generic rendering module" ON)
option(GTS_ENABLE_VULKAN_BACKEND "Build the Vulkan rendering backend" ON)
option(GTS_ENABLE_PHYSICS "Build the physics module" ON)
option(GTS_ENABLE_DEBUGDRAW "Build the debug draw module" ON)
option(GTS_ENABLE_TOOLS "Build the engine tools module" ON)

if(GTS_ENABLE_VULKAN_BACKEND AND NOT GTS_ENABLE_RENDERING)
    message(FATAL_ERROR "GTS_ENABLE_VULKAN_BACKEND requires GTS_ENABLE_RENDERING")
endif()

if(GTS_ENABLE_DEBUGDRAW AND NOT GTS_ENABLE_RENDERING)
    message(FATAL_ERROR "GTS_ENABLE_DEBUGDRAW currently requires GTS_ENABLE_RENDERING")
endif()

if(GTS_ENABLE_TOOLS AND (NOT GTS_ENABLE_RENDERING OR NOT GTS_ENABLE_DEBUGDRAW))
    message(FATAL_ERROR "GTS_ENABLE_TOOLS currently requires GTS_ENABLE_RENDERING and GTS_ENABLE_DEBUGDRAW")
endif()

if(GTS_ENABLE_TOOLS AND NOT GTS_ENABLE_PHYSICS)
    message(FATAL_ERROR "GTS_ENABLE_TOOLS requires GTS_ENABLE_PHYSICS for entity selection metadata")
endif()

if(NOT DEFINED GTS_ENGINE_ROOT)
    get_filename_component(GTS_ENGINE_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
endif()

include("${GTS_ENGINE_ROOT}/cmake/GravitasCompilerWarnings.cmake")

# Core must be processed first — modules and rendering depend on gravitas_core.
add_subdirectory(core)
add_subdirectory(modules)

add_subdirectory(runtime)

# Only complete supported compositions advertise the application facade.
if(TARGET gravitas_runtime)
    add_library(gravitas_engine INTERFACE)
    target_link_libraries(gravitas_engine INTERFACE gravitas_runtime)
    add_library(GravitasEngine ALIAS gravitas_engine)
endif()
