#include "VulkanShader.h"
#include "VulkanShaderConfig.h"
#include "VulkanResult.h"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <vector>

VulkanShader::VulkanShader(const VulkanShaderConfig& config) : device(config.vkDevice)
{
    std::ifstream file(config.shaderFile, std::ios::ate | std::ios::binary);
    if (!file.is_open())
        throw std::runtime_error("Failed to open shader: " + config.shaderFile +
                                 "\n  Current working directory: " + std::filesystem::current_path().string());

    const auto fileSize = file.tellg();
    if (fileSize <= 0 || static_cast<uintmax_t>(fileSize) % sizeof(uint32_t) != 0 ||
        static_cast<uintmax_t>(fileSize) > static_cast<uintmax_t>(std::numeric_limits<std::streamsize>::max()) ||
        static_cast<uintmax_t>(fileSize) / sizeof(uint32_t) > std::vector<uint32_t>().max_size())
        throw std::runtime_error("Invalid SPIR-V shader size: " + config.shaderFile);

    // SPIR-V words require uint32_t alignment, including during module creation.
    std::vector<uint32_t> code(static_cast<size_t>(fileSize) / sizeof(uint32_t));
    file.seekg(0);
    file.read(reinterpret_cast<char*>(code.data()), static_cast<std::streamsize>(fileSize));
    if (!file)
        throw std::runtime_error("Failed to read shader: " + config.shaderFile);
    file.close();
    if (file.fail())
        throw std::runtime_error("Failed to close shader: " + config.shaderFile);

    VkShaderModuleCreateInfo createInfo{};
    createInfo.sType    = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    createInfo.codeSize = static_cast<size_t>(fileSize);
    createInfo.pCode    = code.data();
    requireVulkanSuccess(vkCreateShaderModule(device, &createInfo, nullptr, &shaderModule), "Create shader module");
}

VulkanShader::~VulkanShader()
{
    vkDestroyShaderModule(device, shaderModule, nullptr);
}

VkShaderModule VulkanShader::getShaderModule() const
{
    return shaderModule;
}
