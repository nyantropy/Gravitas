#pragma once

struct EcsControllerContext;

class UiSystem;

namespace gts::ui
{
    struct UiControllerContext
    {
        // Optional borrow for the current controller call; never retain or adopt it.
        UiSystem* ui = nullptr;
    };

    const UiControllerContext& controllerContext(const EcsControllerContext& ctx);

    UiControllerContext& controllerContext(EcsControllerContext& ctx);
} // namespace gts::ui
