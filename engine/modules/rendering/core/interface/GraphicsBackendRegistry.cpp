#include "GraphicsBackendRegistry.h"

#include <stdexcept>
#include <string>

#include "GraphicsConfig.h"
#include "IGtsGraphicsModule.h"

namespace gts::rendering
{
    namespace
    {
        // get the name of the backend, we only have vulkan right now
        const char* graphicsBackendName(GraphicsBackend backend)
        {
            switch (backend)
            {
            case GraphicsBackend::Vulkan:
                return "Vulkan";
            }

            return "Unknown";
        }

    } // namespace

    IGraphicsBackendProvider::~IGraphicsBackendProvider() = default;

    void GraphicsBackendRegistry::registerProvider(const IGraphicsBackendProvider& provider)
    {
        for (const IGraphicsBackendProvider*& registeredProvider : providers)
        {
            if (registeredProvider->backend() == provider.backend())
            {
                // Replace the factory for future create() calls, not an existing backend.
                registeredProvider = &provider;
                return;
            }
        }

        providers.push_back(&provider);
    }

    std::unique_ptr<IGtsGraphicsModule> GraphicsBackendRegistry::create(const GraphicsConfig& config, gts::JobSystem& jobs) const
    {
        // look up a factory without constructing anything; nullptr means unavailable
        const IGraphicsBackendProvider* provider = nullptr;
        for (const IGraphicsBackendProvider* registered : providers)
        {
            if (registered->backend() == config.startup.backend)
            {
                provider = registered;
                break;
            }
        }
        if (provider == nullptr)
        {
            throw std::runtime_error(std::string("No graphics backend provider registered for ") +
                                     graphicsBackendName(config.startup.backend));
        }

        std::unique_ptr<IGtsGraphicsModule> graphics = provider->create(config, jobs);
        if (!graphics)
        {
            throw std::runtime_error(std::string("Graphics backend provider failed to create ") +
                                     graphicsBackendName(config.startup.backend));
        }

        return graphics;
    }
} // namespace gts::rendering
