#include "VulkanPipelineConfig.h"
#include "VulkanStaticVertexDescription.h"
VulkanPipelineConfig::VulkanPipelineConfig() : vertexBindings{VulkanStaticVertexDescription::getBindingDescription()}
{
    const auto attributes = VulkanStaticVertexDescription::getAttributeDescriptions();
    vertexAttributes.assign(attributes.begin(), attributes.end());
}
