#pragma once

#include <memory>

#include "InputBindingRegistry.h"
#include "InputManager.h"
#include "InputWriter.h"
#include "SubscriptionToken.h"

struct GraphicsConfig;
class IGtsGraphicsModule;

// Owns all OS-facing engine subsystems: graphics, windowing, and input.
// GravitasEngine holds one GtsPlatform by value and delegates to it.
class GtsPlatform
{
    public:
    explicit GtsPlatform(const GraphicsConfig& config);
    ~GtsPlatform();

    // Snapshot previous frame, poll OS events, then derive action states.
    // Raw callbacks latch edges; beginFrame clears the previous frame's edges.
    void beginFrame();

    // Exposes the graphics module for render calls.
    IGtsGraphicsModule&   graphics();
    InputBindingRegistry& inputBindings();

    private:
    std::unique_ptr<IGtsGraphicsModule> graphicsModule;
    InputManager                        inputManager;
    InputWriter                         inputWriter;
    InputBindingRegistry                bindingRegistry;
    SubscriptionToken                   keyEventToken;
    SubscriptionToken                   mouseButtonEventToken;
    SubscriptionToken                   cursorPositionEventToken;
    SubscriptionToken                   scrollEventToken;
};
