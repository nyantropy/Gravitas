#include "VulkanInstance.h"

#include <algorithm>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <utility>

#include "VulkanResult.h"

namespace
{
    VKAPI_ATTR VkBool32 VKAPI_CALL instanceDebugCallback(VkDebugUtilsMessageSeverityFlagBitsEXT,
                                                         VkDebugUtilsMessageTypeFlagsEXT,
                                                         const VkDebugUtilsMessengerCallbackDataEXT* data,
                                                         void*)
    {
        std::cerr << "validation layer: " << data->pMessage << std::endl;
        return VK_FALSE;
    }
} // namespace

VulkanInstance::VulkanInstance(VulkanInstanceConfig config) : config(std::move(config))
{
    if (this->config.enableValidationLayers)
    {
        uint32_t count = 0;
        requireVulkanSuccess(vkEnumerateInstanceLayerProperties(&count, nullptr),
                             "failed to enumerate validation layers");
        std::vector<VkLayerProperties> available(count);
        requireVulkanSuccess(vkEnumerateInstanceLayerProperties(&count, available.data()),
                             "failed to read validation layers");
        available.resize(count);
        for (const char* name : validationLayers)
        {
            if (std::none_of(available.begin(),
                             available.end(),
                             [name](const VkLayerProperties& layer)
                             {
                                 return std::strcmp(name, layer.layerName) == 0;
                             }))
                throw std::runtime_error("validation layers requested, but not available!");
        }
    }

    VkApplicationInfo application{};
    application.sType              = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    application.pApplicationName   = this->config.applicationName.c_str();
    application.applicationVersion = VK_MAKE_API_VERSION(1, 0, 0, 0);
    application.pEngineName        = this->config.engineName.c_str();
    application.engineVersion      = this->config.engineVersion;
    application.apiVersion         = VK_API_VERSION_1_0;

    VkDebugUtilsMessengerCreateInfoEXT debug{};
    debug.sType           = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
    debug.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT |
                            VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
                            VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
    debug.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                        VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
    debug.pfnUserCallback = instanceDebugCallback;

    VkInstanceCreateInfo create{};
    create.sType                   = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    create.pApplicationInfo        = &application;
    create.enabledExtensionCount   = static_cast<uint32_t>(this->config.extensions.size());
    create.ppEnabledExtensionNames = this->config.extensions.data();
    if (this->config.enableValidationLayers)
    {
        create.enabledLayerCount   = static_cast<uint32_t>(validationLayers.size());
        create.ppEnabledLayerNames = validationLayers.data();
        create.pNext               = &debug;
    }
    requireVulkanSuccess(vkCreateInstance(&create, nullptr, &instance), "failed to create instance");
    try
    {
        if (this->config.enableValidationLayers)
        {
            const auto createMessenger = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(
                vkGetInstanceProcAddr(instance, "vkCreateDebugUtilsMessengerEXT"));
            destroyMessenger = reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(
                vkGetInstanceProcAddr(instance, "vkDestroyDebugUtilsMessengerEXT"));
            if (createMessenger == nullptr || destroyMessenger == nullptr)
                throw std::runtime_error("failed to load Vulkan debug messenger operations");
            requireVulkanSuccess(createMessenger(instance, &debug, nullptr, &debugMessenger),
                                 "failed to create debug messenger");
        }
    }
    catch (...)
    {
        vkDestroyInstance(instance, nullptr);
        throw;
    }
}

VulkanInstance::~VulkanInstance()
{
    if (debugMessenger != VK_NULL_HANDLE)
        destroyMessenger(instance, debugMessenger, nullptr);
    vkDestroyInstance(instance, nullptr);
}

VkInstance VulkanInstance::getInstance() const
{
    return instance;
}
