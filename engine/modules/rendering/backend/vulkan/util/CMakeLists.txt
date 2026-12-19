find_package(Vulkan REQUIRED)

add_library(gravitas_vulkan_util STATIC
    VulkanResult.cpp
    buffer_util/BufferUtil.cpp
    format_util/FormatUtil.cpp
    image_util/ImageUtil.cpp
    memory_util/MemoryUtil.cpp
)
target_compile_features(gravitas_vulkan_util PUBLIC cxx_std_20)
target_include_directories(gravitas_vulkan_util PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/buffer_util"
    "${CMAKE_CURRENT_SOURCE_DIR}/format_util"
    "${CMAKE_CURRENT_SOURCE_DIR}/image_util"
    "${CMAKE_CURRENT_SOURCE_DIR}/memory_util"
)
target_link_libraries(gravitas_vulkan_util PUBLIC Vulkan::Vulkan PRIVATE gravitas_asset_contracts)
