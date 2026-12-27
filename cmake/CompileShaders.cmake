find_program(GLSLC glslc
    HINTS
        "$ENV{VULKAN_SDK}/bin"
        "/usr/bin"
        "/usr/local/bin"
    REQUIRED
)

set(shader_source_directory "${CMAKE_CURRENT_LIST_DIR}/../shaders")
if(NOT DEFINED SHADER_OUTPUT_DIR)
    set(SHADER_OUTPUT_DIR "${shader_source_directory}")
endif()
file(MAKE_DIRECTORY "${SHADER_OUTPUT_DIR}")

function(gravitas_compile_shader source_name output_name)
    execute_process(
        COMMAND "${GLSLC}" ${ARGN} "${shader_source_directory}/${source_name}"
            -o "${SHADER_OUTPUT_DIR}/${output_name}"
        RESULT_VARIABLE shader_result
    )
    if(NOT shader_result STREQUAL "0")
        message(FATAL_ERROR "Shader compilation failed for ${source_name}: ${shader_result}")
    endif()
endfunction()

gravitas_compile_shader(fragmentshader.frag frag.spv)
gravitas_compile_shader(fragmentshader_pbr.frag frag_pbr.spv)
gravitas_compile_shader(point_light_grid.comp point_light_grid.spv)
gravitas_compile_shader(vertexshader.vert vert.spv)
gravitas_compile_shader(water.vert water_vert.spv)
gravitas_compile_shader(water.frag water_frag.spv)
gravitas_compile_shader(shadow.vert shadow.vert.spv)
gravitas_compile_shader(skinned_vertexshader.vert skinned_vert.spv)
gravitas_compile_shader(skinned_vertexshader.vert skinned_shadow.vert.spv -DSHADOW_PASS)
gravitas_compile_shader(particle_frag.frag particle_frag.spv)
gravitas_compile_shader(particle_vert.vert particle_vert.spv)
gravitas_compile_shader(particle_mesh_frag.frag particle_mesh_frag.spv)
gravitas_compile_shader(particle_mesh_vert.vert particle_mesh_vert.spv)
gravitas_compile_shader(ui_frag.frag ui_frag.spv)
gravitas_compile_shader(ui_vert.vert ui_vert.spv)
gravitas_compile_shader(bloom_frag.frag bloom_frag.spv)
gravitas_compile_shader(upscale_frag.frag upscale_frag.spv)
gravitas_compile_shader(upscale_vert.vert upscale_vert.spv)
