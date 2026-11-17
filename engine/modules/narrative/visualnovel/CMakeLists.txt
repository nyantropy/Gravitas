add_library(gravitas_visualnovel STATIC
    systems/VNSystem.cpp
    ui/VNDialogueComposition.cpp
    ui/VNDialogueUi.cpp
    ui/VNPresentationProfile.cpp
)
target_compile_features(gravitas_visualnovel PUBLIC cxx_std_20)
target_include_directories(gravitas_visualnovel PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/runtime"
    "${CMAKE_CURRENT_SOURCE_DIR}/components"
    "${CMAKE_CURRENT_SOURCE_DIR}/systems"
    "${CMAKE_CURRENT_SOURCE_DIR}/ui"
)
target_link_libraries(gravitas_visualnovel PUBLIC
    gravitas_vn_execution_contracts
    gravitas_dialogue
    gravitas_rendering
)
