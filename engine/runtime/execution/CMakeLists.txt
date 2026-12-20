add_library(gravitas_runtime_execution STATIC
    BuiltinExecutionGroups.cpp
    SceneExecutionProfile.cpp
    SceneExecutionPolicy.cpp
    VNExecutionProfiles.cpp
)
target_compile_features(gravitas_runtime_execution PUBLIC cxx_std_20)
target_include_directories(gravitas_runtime_execution PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(gravitas_runtime_execution PUBLIC
    gravitas_core
    gravitas_rendering_execution_contracts
    gravitas_vn_execution_contracts
)
