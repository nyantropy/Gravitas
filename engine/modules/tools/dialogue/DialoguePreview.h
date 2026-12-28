#pragma once

#include <cstddef>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "DialoguePreviewConfig.h"
#include "DialogueRuntime.h"
#include "DialogueToolCatalog.h"

namespace gts::tools
{
    class DialoguePreview
    {
        public:
        DialoguePreview(const DialogueToolCatalog& catalog, DialoguePreviewConfig config);
        ~DialoguePreview();
        void restart(const dialogue::DialogueGraph& graph, const std::string& start);
        void advance(const dialogue::DialogueGraph& graph, std::size_t choice);
        void stop();
        bool active() const;

        DialogueToolCatalog                           setupCatalog;
        std::vector<dialogue::DialogueAction>         setup;
        std::set<std::string>                         visited;
        std::set<std::pair<std::string, std::size_t>> route;
        std::string                                   current, story, actions, handoff, returnGraph;
        std::vector<std::string>                      options;

        private:
        const DialogueToolCatalog& catalog;
        DialoguePreviewConfig      config;
        std::unique_ptr<ECSWorld>  world;
        dialogue::DialogueRuntime  runtime;
        dialogue::DialogueContext  context();
        void                       showStep(const dialogue::DialogueGraph& graph);
    };
} // namespace gts::tools
