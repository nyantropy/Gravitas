#pragma once

#include <cstdint>

#include "DialoguePresentation.h"
#include "DialogueRuntime.h"
#include "VNRuntime.h"

namespace gts::vn
{
    class DialoguePlayback
    {
        public:
        void                update(VNRuntime&                       view,
                                   const dialogue::DialogueRuntime& dialogue,
                                   const DialoguePresentation&      presentation,
                                   float                            dt);
        bool                acceptsInput(const dialogue::DialogueRuntime& dialogue) const;
        bool                autoAdvance(const dialogue::DialogueRuntime& dialogue) const;
        VNPresentationState snapshot(const VNRuntime& view) const;
        DialogueMode        mode = DialogueMode::World;

        private:
        float         fade        = 0;
        std::uint64_t revision    = 0;
        float         elapsed     = 0;
        float         holdSeconds = 0;
        bool          staged      = false;
    };
} // namespace gts::vn
