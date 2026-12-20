# Telemetry schema and its accumulator remain available in every configuration.
add_library(gravitas_profiling STATIC ISceneFrameStats.cpp
    internal/ProfileAccumulator.cpp internal/ProfileAccumulatorPrint.cpp)
target_compile_features(gravitas_profiling PUBLIC cxx_std_20)
target_include_directories(gravitas_profiling PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

# Accumulation is engine-private; consumers receive frame values and scene hooks.
add_library(gravitas_profiling_access INTERFACE)
target_include_directories(gravitas_profiling_access INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/internal")
target_link_libraries(gravitas_profiling PRIVATE gravitas_profiling_access)
