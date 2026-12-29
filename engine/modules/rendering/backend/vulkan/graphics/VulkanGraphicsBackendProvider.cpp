#include "VulkanGraphicsBackendProvider.h"
#include "VulkanBackendInstaller.h"

#include "VulkanGraphics.h"

namespace gts::rendering
{
    GraphicsBackend VulkanGraphicsBackendProvider::backend() const
    {
        return GraphicsBackend::Vulkan;
    }

    std::unique_ptr<IGtsGraphicsModule> VulkanGraphicsBackendProvider::create(const GraphicsConfig& config,
                                                                              gts::JobSystem&       jobs) const
    {
        return std::make_unique<VulkanGraphics>(config, jobs);
    }

    void installVulkanGraphicsBackend(GraphicsBackendRegistry& registry)
    {
        // static lifetime keeps the registrys borrowed provider pointer valid
        static const VulkanGraphicsBackendProvider provider;
        registry.registerProvider(provider);
    }
} // namespace gts::rendering
