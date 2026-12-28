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
    config.cullMode = VK_CULL_MODE_NONE;
    // The 3 x 3 filter compares neighboring texels at the center's depth, even on sloped surfaces.
    config.depthBiasSlope     = 2.8f;
    config.depthBiasConstant  = 2.0f;
    config.pushConstantSize   = sizeof(glm::mat4);
    config.pushConstantStages = VK_SHADER_STAGE_VERTEX_BIT;
    return config;
}
