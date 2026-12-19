#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "DialogueRegistry.h"
#include "DialogueTypes.h"

namespace gts::dialogue
{
    enum class DialogueRuntimeStatus
    {
        Idle = 0,
        Active,
        Ended
    };

    class DialogueRuntime
    {
        public:
        DialogueRuntime();

        explicit DialogueRuntime(DialogueRuntimeConfig inConfig);

        void setConfig(const DialogueRuntimeConfig& inConfig);

        const DialogueRuntimeConfig& getConfig() const;

        DialogueConditionRegistry& conditions();

        const DialogueConditionRegistry& conditions() const;

        DialogueActionRegistry& actions();

        const DialogueActionRegistry& actions() const;

        bool start(const DialogueGraph& graph, DialogueContext context = {});

        bool start(DialogueGraph&& graph, DialogueContext context = {});

        void end(DialogueContext context = {});

        bool advance(DialogueContext context = {});

        bool selectChoice(std::size_t visibleChoiceIndex, DialogueContext context = {});

        void refreshVisibleChoices(DialogueContext context = {});

        bool isActive() const;

        DialogueRuntimeStatus getStatus() const;

        const DialogueGraph& getGraph() const;

        const DialogueNode* getCurrentNode() const;

        const std::string& getCurrentNodeId() const;

        const std::vector<DialogueVisibleChoice>& getVisibleChoices() const;

        uint64_t getRevision() const;

        private:
        DialogueRuntimeConfig              config;
        DialogueConditionRegistry          conditionRegistry;
        DialogueActionRegistry             actionRegistry;
        DialogueGraph                      activeGraph;
        DialogueRuntimeStatus              status = DialogueRuntimeStatus::Idle;
        std::string                        currentNodeId;
        std::vector<DialogueVisibleChoice> visibleChoices;
        uint64_t                           revision = 1;
        bool                               ending   = false;

        bool enterNode(const std::string& nodeId, DialogueContext context);

        void executeCurrentExitActions(DialogueContext& context);

        bool executeActions(const std::vector<DialogueAction>& actionsToRun, DialogueContext& context);
    };
} // namespace gts::dialogue
