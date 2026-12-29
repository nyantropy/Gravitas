#pragma once

#include <memory>
#include <vector>

#include "GraphicsStartupOptions.h"

namespace gts
{
    class JobSystem;
}

class IGtsGraphicsModule;
struct GraphicsConfig;

namespace gts::rendering
{
    // factory for one backend type; the provider is not a running graphics backend
    // instead it just provides functionality for creation
    class IGraphicsBackendProvider
    {
        public:
        virtual ~IGraphicsBackendProvider();

        virtual GraphicsBackend                     backend() const                          = 0;
        virtual std::unique_ptr<IGtsGraphicsModule> create(const GraphicsConfig& config,
                                                           gts::JobSystem&       jobs) const = 0;
    };

    class GraphicsBackendRegistry
    {
        public:
        // store the provider for later creation
        void registerProvider(const IGraphicsBackendProvider& provider);

        // construct the selected backend and transfer ownership to the caller (GtsPlatform)
        std::unique_ptr<IGtsGraphicsModule> create(const GraphicsConfig& config, gts::JobSystem& jobs) const;

        private:
        // borrowed pointers: registered providers must outlive their use by this registry
        std::vector<const IGraphicsBackendProvider*> providers;
    };
} // namespace gts::rendering
