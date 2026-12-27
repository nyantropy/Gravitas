#include "VulkanPipelineConfig.h"
#include "VulkanStaticVertexDescription.h"
#include "GlmConfig.h"

VulkanPipelineConfig::VulkanPipelineConfig() : vertexBindings{VulkanStaticVertexDescription::getBindingDescription()}
{
    const auto attributes = VulkanStaticVertexDescription::getAttributeDescriptions();
    vertexAttributes.assign(attributes.begin(), attributes.end());
}

VulkanPipelineConfig VulkanPipelineConfig::shadow(VkRenderPass pass, const char* vertexShader)
{
    VulkanPipelineConfig config;
    config.vkRenderPass     = pass;
    config.vertexShaderPath = vertexShader;
    // Thin walls and stair treads must block the light from either side.
    config.cullMode           = VK_CULL_MODE_NONE;
    config.depthBiasSlope     = 1.65f;
    config.depthBiasConstant  = 2.0f;
    config.pushConstantSize   = sizeof(glm::mat4);
    config.pushConstantStages = VK_SHADER_STAGE_VERTEX_BIT;
    return config;
}
