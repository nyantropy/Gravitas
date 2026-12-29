#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

#include "InputBindingRegistry.h"
#include "InputManager.h"
#include "InputWriter.h"
#include "SubscriptionToken.h"

namespace gts
{
    class JobSystem;
}

struct GraphicsConfig;
class IGtsGraphicsModule;

// Owns all OS-facing engine subsystems: graphics, windowing, and input.
// GravitasEngine holds one GtsPlatform by value and delegates to it.
class GtsPlatform
{
    public:
    static std::uint32_t jobWorkerCount();
    GtsPlatform(const GraphicsConfig& config, gts::JobSystem& jobs);
    ~GtsPlatform();

    // Snapshot previous frame, poll OS events, then derive action states.
    // Raw callbacks latch edges; beginFrame clears the previous frame's edges.
    void beginFrame(std::span<const std::string_view> keyboardActions);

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
