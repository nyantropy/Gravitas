add_library(gravitas_rendering_window_contracts STATIC
    ../../init/GraphicsSettings.cpp
    ../../init/RenderSettings.cpp
    ../../init/GraphicsRuntimeState.cpp
)
target_compile_features(gravitas_rendering_window_contracts PUBLIC cxx_std_20)
target_link_libraries(gravitas_rendering_window_contracts PUBLIC gravitas_core)
target_include_directories(gravitas_rendering_window_contracts PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../init"
)
