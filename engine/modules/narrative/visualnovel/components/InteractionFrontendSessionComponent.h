#pragma once

#include <string>

namespace gts::vn
{
    struct InteractionFrontendSessionComponent
    {
        bool        active = false;
        std::string speakerName;
        std::string feedbackText;
    };
} // namespace gts::vn
