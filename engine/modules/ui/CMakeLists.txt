# Retained UI state and interaction; no renderer, windowing or GPU dependency.
add_library(gravitas_ui STATIC
    UiAccessibilityManager.cpp
    UiAnimationManager.cpp
    UiAnimationTypes.cpp
    UiBindingManager.cpp
    UiBindingTypes.cpp
    UiControllerContext.cpp
    UiDocument.cpp
    UiDocumentLayout.cpp
    UiDocumentVisuals.cpp
    UiDragDropManager.cpp
    UiDragTypes.cpp
    UiEvent.cpp
    UiFocusManager.cpp
    UiGridGeometry.cpp
    UiInputDispatcher.cpp
    UiInteraction.cpp
    UiModalManager.cpp
    UiMount.cpp
    UiNavigationGraph.cpp
    UiNavigationTypes.cpp
    UiNode.cpp
    UiPanelSkin.cpp
    UiSurface.cpp
    UiSurfaceMetrics.cpp
    UiTheme.cpp
    UiTypes.cpp
    input/UiDefaultBindings.cpp
    internal/UiNodeQueries.cpp
    internal/UiPropertyAccess.cpp
)
target_compile_features(gravitas_ui PUBLIC cxx_std_20)
target_include_directories(gravitas_ui PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/internal")
target_link_libraries(gravitas_ui PUBLIC gravitas_core gravitas_rendering_contracts)

gravitas_enable_warnings(gravitas_ui)
