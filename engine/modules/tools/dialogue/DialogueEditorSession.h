#pragma once

#include <cstddef>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "DialogueGraphDocument.h"
#include "DirectoryListing.h"
#include "GlmConfig.h"

namespace gts::tools
{
    struct DialogueDraft
    {
        static constexpr float Width      = 288;
        static constexpr float BodyHeight = 106;
        static constexpr float RowHeight  = 32;

        dialogue::DialogueGraphDocument               document;
        std::vector<std::string>                      order;
        std::string                                   selection;
        std::set<std::pair<std::string, std::size_t>> loops;
        glm::vec2                                     pan{68, 48};
        float                                         zoom  = 1;
        bool                                          dirty = false;

        void               arrange(bool preservePositions);
        void               updateLoops();
        void               fit(glm::vec2 size);
        void               focus(const std::string& id, glm::vec2 size);
        static std::size_t rows(const dialogue::DialogueNode& node);
        static float       height(const dialogue::DialogueNode& node);
    };

    class DialogueEditorSession
    {
        public:
        explicit DialogueEditorSession(std::filesystem::path directory);

        void           refresh();
        void           open(const std::string& file);
        DialogueDraft* current();

        std::vector<std::string> files;
        std::string              selected;
        std::string              error;

        private:
        std::filesystem::path                root;
        DirectoryListing                     listing{".json"};
        std::map<std::string, DialogueDraft> drafts;
    };
} // namespace gts::tools
