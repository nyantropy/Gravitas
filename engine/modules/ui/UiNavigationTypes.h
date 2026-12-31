#pragma once

#include <array>

#include <cstddef>
#include "EnumName.h"

#include <cstdint>
#include <string>

#include "UiHandle.h"
#include "UiInteraction.h"

enum class UiNavigationRole : uint8_t
{
    Generic = 0,
    Button,
    Checkbox,
    Slider,
    List,
    Tree,
    TextBox,
    Menu,
    Tab,
    Window,
    Toolbar,
    Graph,
    Viewport
};

inline constexpr std::array uiNavigationRoleNames{gts::EnumName{UiNavigationRole::Generic, "Generic"},
                                                  gts::EnumName{UiNavigationRole::Button, "Button"},
                                                  gts::EnumName{UiNavigationRole::Checkbox, "Checkbox"},
                                                  gts::EnumName{UiNavigationRole::Slider, "Slider"},
                                                  gts::EnumName{UiNavigationRole::List, "List"},
                                                  gts::EnumName{UiNavigationRole::Tree, "Tree"},
                                                  gts::EnumName{UiNavigationRole::TextBox, "TextBox"},
                                                  gts::EnumName{UiNavigationRole::Menu, "Menu"},
                                                  gts::EnumName{UiNavigationRole::Tab, "Tab"},
                                                  gts::EnumName{UiNavigationRole::Window, "Window"},
                                                  gts::EnumName{UiNavigationRole::Toolbar, "Toolbar"},
                                                  gts::EnumName{UiNavigationRole::Graph, "Graph"},
                                                  gts::EnumName{UiNavigationRole::Viewport, "Viewport"}};

static constexpr int         UI_NAVIGATION_AUTO_TAB_INDEX  = -1;
static constexpr std::size_t UI_NAVIGATION_DIRECTION_COUNT = 7;

std::size_t uiNavigationDirectionIndex(UiNavigationDirection direction);

struct UiNavigationNodeDesc
{
    bool                                                focusable = true;
    bool                                                enabled   = true;
    UiNavigationRole                                    role      = UiNavigationRole::Generic;
    uint32_t                                            scope     = 0;
    std::string                                         group;
    int                                                 tabIndex           = UI_NAVIGATION_AUTO_TAB_INDEX;
    bool                                                wrapNavigation     = false;
    bool                                                activateOnSubmit   = true;
    bool                                                verticalAdjustment = false;
    std::array<UiHandle, UI_NAVIGATION_DIRECTION_COUNT> neighbors          = {UI_INVALID_HANDLE,
                                                                              UI_INVALID_HANDLE,
                                                                              UI_INVALID_HANDLE,
                                                                              UI_INVALID_HANDLE,
                                                                              UI_INVALID_HANDLE,
                                                                              UI_INVALID_HANDLE,
                                                                              UI_INVALID_HANDLE};
};

struct UiNavigationMoveResult
{
    bool                  requested       = false;
    bool                  moved           = false;
    bool                  blocked         = false;
    bool                  wrapped         = false;
    UiNavigationDirection direction       = UiNavigationDirection::None;
    UiInputDeviceId       deviceId        = UI_PRIMARY_INPUT_DEVICE;
    UiHandle              from            = UI_INVALID_HANDLE;
    UiHandle              to              = UI_INVALID_HANDLE;
    bool                  adjustRequested = false;
};

struct UiNavigationSubmitResult
{
    bool            requested = false;
    bool            submitted = false;
    bool            blocked   = false;
    UiInputDeviceId deviceId  = UI_PRIMARY_INPUT_DEVICE;
    UiHandle        target    = UI_INVALID_HANDLE;
};
