# Upstream miniaudio 0.11.26, MIT-0 option. Compile the unmodified C implementation once.
set(miniaudio_dir "${GTS_ENGINE_ROOT}/external/miniaudio")
add_library(gravitas_miniaudio STATIC "${miniaudio_dir}/miniaudio.c")
target_include_directories(gravitas_miniaudio SYSTEM PUBLIC "${miniaudio_dir}")
target_compile_definitions(gravitas_miniaudio PUBLIC MA_NO_NULL)
if(UNIX)
    find_package(Threads REQUIRED)
    target_link_libraries(gravitas_miniaudio PRIVATE Threads::Threads ${CMAKE_DL_LIBS} m)
endif()

add_library(gravitas_audio STATIC api/Audio.cpp backend/Clip.cpp api/AudioControllerContext.cpp runtime/AudioRuntime.cpp)
target_compile_features(gravitas_audio PUBLIC cxx_std_20)
target_include_directories(gravitas_audio PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/api")
target_include_directories(gravitas_audio PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/backend")
target_link_libraries(gravitas_audio PUBLIC gravitas_core PRIVATE gravitas_miniaudio)
gravitas_enable_warnings(gravitas_audio)

add_library(gravitas_audio_runtime_access INTERFACE)
target_include_directories(gravitas_audio_runtime_access INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/runtime")
