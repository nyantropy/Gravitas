#pragma once

#include "EcsExecutionSelection.h"

namespace gts::execution::groups
{

    inline constexpr EcsSystemGroup Always     = static_cast<EcsSystemGroup>(1ull << 0);
    inline constexpr EcsSystemGroup Gameplay   = static_cast<EcsSystemGroup>(1ull << 1);
    inline constexpr EcsSystemGroup Physics    = static_cast<EcsSystemGroup>(1ull << 2);
    inline constexpr EcsSystemGroup Camera     = static_cast<EcsSystemGroup>(1ull << 3);
    inline constexpr EcsSystemGroup RenderPrep = static_cast<EcsSystemGroup>(1ull << 4);
    inline constexpr EcsSystemGroup Particles  = static_cast<EcsSystemGroup>(1ull << 5);
    inline constexpr EcsSystemGroup Animation  = static_cast<EcsSystemGroup>(1ull << 6);
    inline constexpr EcsSystemGroup Audio      = static_cast<EcsSystemGroup>(1ull << 7);
    inline constexpr EcsSystemGroup Ui         = static_cast<EcsSystemGroup>(1ull << 8);
    inline constexpr EcsSystemGroup Dialogue   = static_cast<EcsSystemGroup>(1ull << 9);
    inline constexpr EcsSystemGroup VN         = static_cast<EcsSystemGroup>(1ull << 10);
    inline constexpr EcsSystemGroup Tools      = static_cast<EcsSystemGroup>(1ull << 11);
} // namespace gts::execution::groups

const char* ecsSystemGroupName(EcsSystemGroup group);
