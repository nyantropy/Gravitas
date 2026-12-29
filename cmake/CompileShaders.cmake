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
    get_filename_component(output_directory "${SHADER_OUTPUT_DIR}/${output_name}" DIRECTORY)
    file(MAKE_DIRECTORY "${output_directory}")
    execute_process(
        COMMAND "${GLSLC}" "-I${shader_source_directory}/shared" ${ARGN} "${shader_source_directory}/${source_name}"
            -o "${SHADER_OUTPUT_DIR}/${output_name}"
        RESULT_VARIABLE shader_result
    )
    if(NOT shader_result STREQUAL "0")
        message(FATAL_ERROR "Shader compilation failed for ${source_name}: ${shader_result}")
    endif()
endfunction()

gravitas_compile_shader(scene/unlit.frag scene/unlit.frag.spv)
gravitas_compile_shader(scene/surface.frag scene/surface.frag.spv)
gravitas_compile_shader(lighting/point_light_grid.comp lighting/point_light_grid.comp.spv)
gravitas_compile_shader(scene/static.vert scene/static.vert.spv)
gravitas_compile_shader(scene/water/water.vert scene/water/water.vert.spv)
gravitas_compile_shader(scene/water/water.frag scene/water/water.frag.spv)
gravitas_compile_shader(shadow/static.vert shadow/static.vert.spv)
gravitas_compile_shader(scene/skinned.vert scene/skinned.vert.spv)
gravitas_compile_shader(scene/skinned.vert shadow/skinned.vert.spv -DSHADOW_PASS)
gravitas_compile_shader(particles/billboard.frag particles/billboard.frag.spv)
gravitas_compile_shader(particles/billboard.vert particles/billboard.vert.spv)
gravitas_compile_shader(particles/mesh.frag particles/mesh.frag.spv)
gravitas_compile_shader(particles/mesh.vert particles/mesh.vert.spv)
gravitas_compile_shader(ui/ui.frag ui/ui.frag.spv)
gravitas_compile_shader(ui/ui.vert ui/ui.vert.spv)
gravitas_compile_shader(scene_output/bloom.frag scene_output/bloom.frag.spv)
gravitas_compile_shader(scene_output/composite.frag scene_output/composite.frag.spv)
gravitas_compile_shader(scene_output/fullscreen.vert scene_output/fullscreen.vert.spv)
