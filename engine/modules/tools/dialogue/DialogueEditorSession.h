#pragma once

#include <cstddef>
#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "DialogueGraphDocument.h"
#include "DialoguePresentation.h"
#include "DirectoryListing.h"
#include "DialogueToolCatalog.h"
#include "EditHistory.h"
#include "GlmConfig.h"

namespace gts::tools
{
    struct DialogueBranch
    {
        struct Card
        {
            dialogue::DialogueNode node;
            glm::vec2              position{};
            vn::DialogueCue        cue;
        };

        std::string                      source;
        vn::DialogueMode                 mode = vn::DialogueMode::World;
        std::map<int, vn::DialogueStage> stages;
        std::vector<Card>                cards;
    };

    struct DialogueDraft
    {
        static constexpr float Width      = 288;
        static constexpr float BodyHeight = 106;
        static constexpr float RowHeight  = 46;

        dialogue::DialogueGraphDocument               document;
        vn::DialoguePresentation                      presentation;
        std::vector<std::string>                      order;
        std::string                                   selection;
        std::optional<std::set<std::string>>          marked;
        std::set<std::pair<std::string, std::size_t>> loops;
        std::vector<dialogue::DialogueIssue>          issues;
        glm::vec2                                     pan{68, 48};
        float                                         zoom = 1;

        struct Snapshot
        {
            dialogue::DialogueGraphDocument document;
            vn::DialoguePresentation        presentation;
            std::vector<std::string>        order;
            std::string                     selection;
        };
        EditHistory<Snapshot>                          history;
        std::optional<std::filesystem::file_time_type> sourceTime;
        std::optional<std::filesystem::file_time_type> presentationTime;
        void                                           editText(std::string& field, const std::string& text);
        void                                           finishTyping();
        bool                                           dirty() const;
        bool                                           canRestore(bool redo) const;
        void                                           checkpoint();
        void                                           restore(bool redo);
        DialogueBranch                                 copy() const;
        void                                           insertCards(DialogueBranch branch, glm::vec2 size);
        void                                           rename(const std::string& id);
        void                                           deleteNode();

        void               arrange(bool preservePositions);
        bool               validate(const DialogueToolCatalog& catalog);
        void               fit(glm::vec2 size);
        void               focus(const std::string& id, glm::vec2 size);
        static std::size_t rows(const dialogue::DialogueNode& node);
        static float       height(const dialogue::DialogueNode& node);

        private:
        bool                    needsValidation = true;
        std::optional<Snapshot> beforeTyping;
        std::string             originalText;
    };

    class DialogueEditorSession
    {
        public:
        DialogueEditorSession(std::filesystem::path directory, DialogueToolCatalog catalog);

        void           create(std::string file, const std::string& graphId);
        void           refresh();
        void           open(const std::string& file, bool reload = false);
        void           save();
        bool           dirty(const std::string& file) const;
        DialogueDraft* current();

        std::optional<glm::vec2> previewCanvasSize;
        DialogueBranch           clipboard;
        DialogueToolCatalog      catalog;
        std::vector<std::string> files;
        std::string              selected;
        std::string              error;

        private:
        std::filesystem::path                root;
        DirectoryListing                     listing{".json"};
        std::map<std::string, DialogueDraft> drafts;
    };
} // namespace gts::tools
