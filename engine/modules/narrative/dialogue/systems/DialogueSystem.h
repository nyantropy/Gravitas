#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "ECSControllerSystem.h"

namespace gts::dialogue
{
    class DialogueSystem : public ECSControllerSystem
    {
        public:
        void update(const EcsControllerContext& ctx) override;
        static void startRequestedDialogue(const EcsControllerContext& ctx);

        private:
        bool        previouslyActive      = false;
        uint64_t    lastPublishedRevision = 0;
        std::string lastStartedGraphId;
        std::vector<std::size_t> publishedChoices;
    };
} // namespace gts::dialogue
