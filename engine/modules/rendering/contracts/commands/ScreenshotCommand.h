#pragma once

#include <string>

class GtsCommandBuffer;

namespace gts::rendering
{
    // take a screenshot
    void requestScreenshot(GtsCommandBuffer& commands, std::string directory = {});
} // namespace gts::rendering
