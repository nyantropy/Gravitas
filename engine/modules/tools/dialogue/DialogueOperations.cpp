#include "DialogueOperations.h"

#include <algorithm>
#include <charconv>
#include <stdexcept>

namespace gts::tools
{
    const DialogueOperation* findOperation(const std::vector<DialogueOperation>& operations, const std::string& id)
    {
        const auto found = std::ranges::find(operations, id, &DialogueOperation::id);
        return found == operations.end() ? nullptr : &*found;
    }

    const DialogueOperation* dialogueHandoff(const DialogueToolCatalog& catalog, const dialogue::DialogueChoice& choice)
    {
        if (!choice.targetNode.empty())
            return nullptr;
        for (const auto& action : choice.actions)
        {
            const auto* operation = findOperation(catalog.actions, action.id);
            if (operation && !operation->returnGraphId.empty())
                return operation;
        }
        return nullptr;
    }

    const std::vector<std::string>& argumentOptions(const DialogueArgument& argument)
    {
        static const std::vector<std::string> boolean{"true", "false"};
        return argument.kind == DialogueArgumentKind::Boolean ? boolean : argument.options;
    }

    bool validArgument(const DialogueArgument& argument, const std::string& value)
    {
        if (argument.kind == DialogueArgumentKind::Integer)
        {
            int        number;
            const auto end    = value.data() + value.size();
            const auto result = std::from_chars(value.data(), end, number);
            return result.ec == std::errc{} && result.ptr == end;
        }
        if (argument.kind == DialogueArgumentKind::Text)
            return value.find_first_not_of(" \t\r\n") != std::string::npos;
        const auto& options = argumentOptions(argument);
        return std::ranges::find(options, value) != options.end();
    }

    namespace
    {
        template <class Item>
        void validate(const std::string&                    id,
                      const std::vector<Item>&              list,
                      const std::vector<DialogueOperation>& operations,
                      bool                                  allowHandoff)
        {
            for (const auto& item : list)
            {
                const auto* operation = findOperation(operations, item.id);
                if (!operation)
                    continue;
                if (!operation->returnGraphId.empty())
                {
                    if (!allowHandoff)
                        throw std::runtime_error(id + " / " + operation->label +
                                                 " needs a terminal choice with one handoff.");
                    allowHandoff = false;
                }
                for (const auto& argument : operation->arguments)
                {
                    const auto found = item.args.find(argument.key);
                    if (found == item.args.end() ? !argument.optional : !validArgument(argument, found->second))
                        throw std::runtime_error(id + " / " + operation->label + " / " + argument.label +
                                                 " is missing or invalid.");
                }
            }
        }
    } // namespace

    void validateDialogueOperations(const DialogueToolCatalog&                   catalog,
                                    const dialogue::DialogueGraph&               graph,
                                    const std::vector<dialogue::DialogueAction>& setup)
    {
        validate("Initial values", setup, catalog.actions, false);
        for (const auto& [id, node] : graph.nodes)
        {
            validate(id, node.onEnterActions, catalog.actions, false);
            validate(id, node.onExitActions, catalog.actions, false);
            for (const auto& choice : node.choices)
            {
                validate(id, choice.conditions, catalog.conditions, false);
                validate(id, choice.actions, catalog.actions, choice.targetNode.empty());
            }
        }
    }
} // namespace gts::tools
