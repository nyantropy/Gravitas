#pragma once

#include <string>
#include <vector>

#include "VNTypes.h"

namespace gts::vn
{
    struct VNContinuePromptState
    {
        bool        available = false;
        std::string bindingLabel;
    };

    struct VNPresentationState
    {
        bool                      active  = false;
        float                     fade    = 0;
        bool                      ambient = false;
        VNBackground              background;
        float                     dimming = 0.0f;
        std::vector<VNSpriteView> sprites;
        VNDialogueState           dialogue;
        VNContinuePromptState     continuePrompt;
    };
} // namespace gts::vn
