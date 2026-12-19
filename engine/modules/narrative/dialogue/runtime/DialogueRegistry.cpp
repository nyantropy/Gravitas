#include "DialogueRegistry.h"

#include <utility>

namespace gts::dialogue
{
    void DialogueConditionRegistry::registerCondition(const std::string& id, DialogueConditionHandler handler)
    {
        if (id.empty())
            return;

        handlers[id] = std::move(handler);
    }

    void DialogueConditionRegistry::unregisterCondition(const std::string& id)
    {
        handlers.erase(id);
    }

    bool DialogueConditionRegistry::hasCondition(const std::string& id) const
    {
        return handlers.contains(id);
    }

    bool DialogueConditionRegistry::evaluate(const DialogueCondition& condition, const DialogueContext& context) const
    {
        const auto it = handlers.find(condition.id);
        if (it == handlers.end())
            return false;

        return it->second(condition, context);
    }

    void DialogueActionRegistry::registerAction(const std::string& id, DialogueActionHandler handler)
    {
        if (id.empty())
            return;

        handlers[id] = std::move(handler);
    }

    void DialogueActionRegistry::unregisterAction(const std::string& id)
    {
        handlers.erase(id);
    }

    bool DialogueActionRegistry::hasAction(const std::string& id) const
    {
        return handlers.contains(id);
    }

    bool DialogueActionRegistry::execute(const DialogueAction& action, DialogueContext& context) const
    {
        const auto it = handlers.find(action.id);
        if (it == handlers.end())
            return false;

        it->second(action, context);
        return true;
    }
} // namespace gts::dialogue
