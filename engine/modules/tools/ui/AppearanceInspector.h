#pragma once

#include <string>
#include "Appearance.h"

namespace gts::tools
{
    struct ToolPropertySection;
    struct ToolPropertyDescriptor;
    ToolPropertyDescriptor appearanceSelector(const assets::AssetAppearances& choices, const std::string& selected);
    struct AssetBrowserEntry;
    struct AssetPreviewPlayback;

    ToolPropertySection describeAppearance(const AssetBrowserEntry& asset, const AssetPreviewPlayback& playback);
} // namespace gts::tools
