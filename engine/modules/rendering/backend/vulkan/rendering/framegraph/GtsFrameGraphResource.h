#pragma once
#include <cstdint>
#include <vulkan/vulkan.h>

// Identifies the category of a frame graph resource.
// External persistent resource (swapchain image, depth attachment).
// Owned outside the graph; the graph only tracks layout.
// Temporary render target created and destroyed by the graph.
// Lives only for the duration of one compiled frame graph.
// All resources are now borrowed imports; transient ownership is removed.

// Describes how a stage accesses a resource.
struct GtsResourceAccess
{
    VkPipelineStageFlags stageMask;
    VkAccessFlags        accessMask;
    VkImageLayout        layout;
};

// A frame graph resource handle.
// Stages reference resources by handle returned from importResource /
// createTransientResource.  The graph owns layout tracking.
// Stages now obtain handles only through importResource().
struct GtsFrameGraphResource
{
    VkImageAspectFlags aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    // Current tracked layout — updated by the graph as stages execute.
    VkImageLayout currentLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    // Vulkan handles — set for imported resources; allocated by graph for transient.
    // Images remain borrowed throughout graph execution.
    VkImage image = VK_NULL_HANDLE;
    // only for transient resources
    // No graph-owned memory remains.
};

// Index into GtsFrameGraph's resource list.
using GtsResourceHandle                                 = uint32_t;
static constexpr GtsResourceHandle GTS_INVALID_RESOURCE = UINT32_MAX;
