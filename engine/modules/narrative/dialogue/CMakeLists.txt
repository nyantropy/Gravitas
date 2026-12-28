add_library(gravitas_dialogue STATIC
    components/DialogueRuntimeComponent.cpp
    runtime/DialogueGraphDocument.cpp
    runtime/DialogueOperations.cpp
    runtime/DialogueRegistry.cpp
    runtime/DialogueRuntime.cpp
    runtime/DialogueTypes.cpp
    systems/DialogueContextHelpers.cpp
    systems/DialogueSystem.cpp
)
target_compile_features(gravitas_dialogue PUBLIC cxx_std_20)
target_include_directories(gravitas_dialogue PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/runtime"
    "${CMAKE_CURRENT_SOURCE_DIR}/components"
    "${CMAKE_CURRENT_SOURCE_DIR}/events"
    "${CMAKE_CURRENT_SOURCE_DIR}/systems"
)
target_link_libraries(gravitas_dialogue PUBLIC gravitas_core)
