#pragma once

class ECSWorld;
class IResourceProvider;

namespace gts::rendering
{
    struct RendererExecutionInputs;

    // The host supplies the same provider for allocation and release until the world is cleared.
    struct RendererWorldInstaller
    {
        IResourceProvider* resources = nullptr;

        void install(ECSWorld& world, const RendererExecutionInputs& execution) const;
    };
} // namespace gts::rendering
