#pragma once

#include "UiMountTypes.h"

#include <array>
#include "EnumName.h"

#include <cstdint>
#include <string>

#include "UiAnimationManager.h"
#include "UiAccessibilityManager.h"
#include "UiBindingManager.h"
#include "UiDocument.h"
#include "UiDragDropManager.h"
#include "UiFocusManager.h"
#include "UiInputDispatcher.h"
#include "UiInteraction.h"
#include "UiModalManager.h"
#include "UiMount.h"
#include "UiNavigationGraph.h"
#include "UiTheme.h"
#include "UiTypes.h"

enum class UiSurfaceKind : uint8_t
{
    Screen = 0,
    Viewport,
    RenderTarget,
    World,
    Window,
    Custom
};

inline constexpr std::array uiSurfaceKindNames{gts::EnumName{UiSurfaceKind::Screen, "Screen"},
                                               gts::EnumName{UiSurfaceKind::Viewport, "Viewport"},
                                               gts::EnumName{UiSurfaceKind::RenderTarget, "RenderTarget"},
                                               gts::EnumName{UiSurfaceKind::World, "World"},
                                               gts::EnumName{UiSurfaceKind::Window, "Window"},
                                               gts::EnumName{UiSurfaceKind::Custom, "Custom"}};

struct UiSurfaceDesc
{
    std::string   name;
    UiSurfaceKind kind          = UiSurfaceKind::Screen;
    int           order         = 0;
    UiRect        rect          = {0.0f, 0.0f, 1.0f, 1.0f};
    bool          visible       = true;
    bool          enabled       = true;
    bool          inputEnabled  = true;
    bool          renderEnabled = true;
    bool          passThroughEmpty = false;
};

class UiSurface
{
    public:
    UiSurface();
    UiSurface(UiSurfaceId surfaceId, const UiSurfaceDesc& desc);

    void reset(UiSurfaceId surfaceId, const UiSurfaceDesc& desc);
    void clear();
    void clearInteractionState();

    UiSurfaceId          id() const;
    const UiSurfaceDesc& desc() const;
    const std::string&   name() const;
    UiSurfaceKind        kind() const;
    int                  order() const;
    const UiRect&        rect() const;
    bool                 isVisible() const;
    bool                 isEnabled() const;
    bool                 inputEnabled() const;
    bool                 renderEnabled() const;

    bool         setDesc(const UiSurfaceDesc& desc);
    bool         participatesInInput() const;
    bool         participatesInRendering() const;
    bool         containsScreenPoint(float x, float y) const;
    bool         hasPointerOwnership(UiPointerId pointerId = UI_PRIMARY_POINTER) const;
    bool         hasKeyboardOwnership() const;
    UiInputFrame toLocalInput(const UiInputFrame& input) const;

    UiDocument&                   document();
    const UiDocument&             document() const;
    UiFocusManager&               focusManager();
    const UiFocusManager&         focusManager() const;
    UiModalManager&               modalManager();
    const UiModalManager&         modalManager() const;
    UiMountManager&               mountManager();
    const UiMountManager&         mountManager() const;
    UiInputDispatcher&            inputDispatcher();
    const UiInputDispatcher&      inputDispatcher() const;
    UiDragDropManager&            dragDropManager();
    const UiDragDropManager&      dragDropManager() const;
    UiNavigationGraph&            navigationGraph();
    const UiNavigationGraph&      navigationGraph() const;
    UiAnimationManager&           animationManager();
    const UiAnimationManager&     animationManager() const;
    UiAccessibilityFrameResult    updateAccessibility();
    UiAccessibilityManager&       accessibilityManager();
    const UiAccessibilityManager& accessibilityManager() const;
    UiBindingManager&             bindingManager();
    const UiBindingManager&       bindingManager() const;
    UiTheme&                      theme();
    const UiTheme&                theme() const;
    void                          setTheme(const UiTheme& theme);

    private:
    UiSurfaceId            surfaceId = UI_INVALID_SURFACE;
    UiSurfaceDesc          surfaceDesc;
    UiDocument             documentState;
    UiFocusManager         focusState;
    UiModalManager         modalState;
    UiMountManager         mountState;
    UiInputDispatcher      dispatcher;
    UiDragDropManager      dragDropState;
    UiNavigationGraph      navigationState;
    UiAnimationManager     animationState;
    UiAccessibilityManager accessibilityState;
    UiBindingManager       bindingState;
    UiTheme                themeState;
};
