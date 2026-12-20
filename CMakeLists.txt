cmake_minimum_required(VERSION 3.20)
project(GravitasEngine VERSION 0.1.0 LANGUAGES C CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

set(GTS_ENGINE_ROOT "${CMAKE_CURRENT_LIST_DIR}")
option(GTS_BUILD_ASSETC "Build the Gravitas command-line asset cooker" ON)

add_subdirectory(engine)
if(GTS_BUILD_ASSETC AND TARGET gravitas_model_cooking)
    add_subdirectory(tools/assetc)
endif()

# ── Shader compilation ─────────────────────────────────────────────────────────
find_program(GLSLC glslc
    HINTS
        "$ENV{VULKAN_SDK}/bin"
        "/usr/bin"
        "/usr/local/bin"
)

if(GLSLC)
    add_custom_target(compile_shaders
        COMMAND "${CMAKE_COMMAND}"
            "-DGLSLC=${GLSLC}"
            -P "${GTS_ENGINE_ROOT}/cmake/CompileShaders.cmake"
        COMMENT "Compiling GLSL shaders to SPIR-V"
        VERBATIM
    )
else()
    message(WARNING
        "glslc not found — shader recompilation unavailable. "
        "Pre-compiled SPIR-V binaries in shaders/ are used. "
        "Install the Vulkan SDK to enable shader compilation."
    )
endif()
