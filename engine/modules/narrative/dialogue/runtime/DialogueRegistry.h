#pragma once

#include <functional>
#include <string>
#include <unordered_map>

#include "DialogueTypes.h"

class ECSWorld;
struct EcsControllerContext;

namespace gts::dialogue
{
    struct DialogueContext
    {
        // Optional borrow for this callback/operation; never retain or adopt it.
        ECSWorld* world = nullptr;
        // The frame borrow expires with the current controller call.
        const EcsControllerContext*                                        frame = nullptr;
        std::string                                                        graphId;
        std::string                                                        nodeId;
        std::unordered_map<std::string, std::string>                       variables;
        std::function<void(const DialogueAction&, const DialogueContext&)> actionRequested;
    };

    using DialogueConditionHandler = std::function<bool(const DialogueCondition&, const DialogueContext&)>;

    using DialogueActionHandler = std::function<void(const DialogueAction&, DialogueContext&)>;

    class DialogueConditionRegistry
    {
        public:
        void registerCondition(const std::string& id, DialogueConditionHandler handler);

        void unregisterCondition(const std::string& id);

        bool hasCondition(const std::string& id) const;

        bool evaluate(const DialogueCondition& condition, const DialogueContext& context) const;

        private:
        std::unordered_map<std::string, DialogueConditionHandler> handlers;
    };

    class DialogueActionRegistry
    {
        public:
        void registerAction(const std::string& id, DialogueActionHandler handler);

        void unregisterAction(const std::string& id);

        bool hasAction(const std::string& id) const;

        bool execute(const DialogueAction& action, DialogueContext& context) const;

        private:
        std::unordered_map<std::string, DialogueActionHandler> handlers;
    };
} // namespace gts::dialogue
