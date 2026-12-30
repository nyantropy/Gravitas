#include "GtsSvgDecode.h"

#include <cmath>
#include <memory>

#define NANOSVG_IMPLEMENTATION
#include <nanosvg.h>
#define NANOSVGRAST_IMPLEMENTATION
#include <nanosvgrast.h>

bool decodeGtsSvg(const std::filesystem::path& path, GtsDecodedImage& texture, std::string* error)
{
    std::unique_ptr<NSVGimage, decltype(&nsvgDelete)> svg(nsvgParseFromFile(path.string().c_str(), "px", 96.0f),
                                                          nsvgDelete);
    if (!svg || !svg->shapes || !(svg->width > 0 && svg->width <= 4096 && svg->height > 0 && svg->height <= 4096))
    {
        if (error)
            *error = "Invalid SVG or dimensions outside (0, 4096]: " + path.string();
        return false;
    }
    std::unique_ptr<NSVGrasterizer, decltype(&nsvgDeleteRasterizer)> rasterizer(nsvgCreateRasterizer(),
                                                                                nsvgDeleteRasterizer);
    if (!rasterizer)
    {
        if (error)
            *error = "Could not create SVG rasterizer";
        return false;
    }
    const int width            = static_cast<int>(std::ceil(svg->width));
    const int height           = static_cast<int>(std::ceil(svg->height));
    texture.width              = width;
    texture.height             = height;
    texture.sourceChannelCount = 4;
    texture.rgba8Pixels.resize(width * height * 4);
    nsvgRasterize(rasterizer.get(), svg.get(), 0, 0, 1, texture.rgba8Pixels.data(), width, height, width * 4);
    return true;
}
