#pragma once

#include <string>

#include "UiTypes.h"
#include "VNPresentationProfile.h"

struct BitmapFont;

namespace gts::vn
{
    struct VNDialogueUiConfig
    {
        // Optional scene-owned font; must outlive the mounted UI.
        BitmapFont*           font               = nullptr;
        UiColor               dimColor           = {0.0f, 0.0f, 0.0f, 1.0f};
        VNPresentationProfile profile            = defaultVNPresentationProfile();
        bool                  showContinuePrompt = true;
        std::string           continueCaption    = "Continue";
        std::string           unboundCaption     = "UNBOUND";
    };

} // namespace gts::vn
