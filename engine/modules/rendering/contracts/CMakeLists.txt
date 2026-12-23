# Lightweight rendering identities, events, frame modes and viewport geometry; no backend.
add_library(gravitas_rendering_contracts STATIC RenderViewport.cpp)
target_compile_features(gravitas_rendering_contracts PUBLIC cxx_std_20)
target_include_directories(gravitas_rendering_contracts PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
