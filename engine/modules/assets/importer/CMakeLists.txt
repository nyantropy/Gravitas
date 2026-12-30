
# Shared CPU decoder implementation; rendering and cooking use the same stb symbols.
add_library(gravitas_image_decode STATIC StbImageImplementation.cpp image/GtsImageDecode.cpp)
target_include_directories(gravitas_image_decode PRIVATE "${GTS_ENGINE_ROOT}/external/stb")
target_compile_features(gravitas_image_decode PUBLIC cxx_std_20)

target_include_directories(gravitas_image_decode PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/image")

if(GTS_ENABLE_RENDERING AND GTS_ENABLE_VULKAN_BACKEND)
    add_library(gravitas_svg_decode STATIC svg/GtsSvgDecode.cpp)
    target_include_directories(gravitas_svg_decode PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/svg")
    target_include_directories(gravitas_svg_decode SYSTEM PRIVATE "${GTS_ENGINE_ROOT}/external/nanosvg")
    target_link_libraries(gravitas_svg_decode PUBLIC gravitas_image_decode)
endif()
