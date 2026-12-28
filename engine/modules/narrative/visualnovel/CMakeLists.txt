add_library(gravitas_vn_runtime STATIC
    runtime/VNRuntime.cpp
    runtime/VNStage.cpp
    runtime/VNTypes.cpp
    runtime/VNCommandRegistry.cpp
)
target_compile_features(gravitas_vn_runtime PUBLIC cxx_std_20)
target_include_directories(gravitas_vn_runtime PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/runtime")
target_link_libraries(gravitas_vn_runtime PUBLIC gravitas_core)

if(GTS_ENABLE_RENDERING)
    add_library(gravitas_vn_frontend STATIC
        ui/internal/VNFrontend.cpp
        ui/internal/VNDialogueUi.cpp
        ui/VNPresentationProfile.cpp
        ui/VNDialogueView.cpp
        components/InteractionFrontendSessionComponent.cpp
        components/VNExternalPresentationComponent.cpp
    )
    target_compile_features(gravitas_vn_frontend PUBLIC cxx_std_20)
    target_include_directories(gravitas_vn_frontend
        PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/ui" "${CMAKE_CURRENT_SOURCE_DIR}/components"
        PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/ui/internal"
    )
    target_link_libraries(gravitas_vn_frontend PUBLIC gravitas_vn_runtime gravitas_rendering)

    add_library(gravitas_visualnovel STATIC
        systems/VNSystem.cpp
        systems/DialoguePresentation.cpp
        systems/DialoguePlayback.cpp
    )
    target_compile_features(gravitas_visualnovel PUBLIC cxx_std_20)
    target_include_directories(gravitas_visualnovel
        PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/systems"
        PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/ui/internal"
    )
    target_link_libraries(gravitas_visualnovel PUBLIC
        gravitas_vn_runtime
        gravitas_vn_execution_contracts
        gravitas_dialogue
        gravitas_vn_frontend
    )
endif()
