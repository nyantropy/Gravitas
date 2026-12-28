#include "DialogueOperations.h"

#include <algorithm>
#include <charconv>

namespace gts::dialogue
{
    const DialogueOperation* findOperation(const std::vector<DialogueOperation>& operations, const std::string& id)
    {
        const auto found = std::ranges::find(operations, id, &DialogueOperation::id);
        return found == operations.end() ? nullptr : &*found;
    }

    const DialogueOperation* dialogueHandoff(const DialogueOperations& catalog, const DialogueChoice& choice)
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

    std::optional<int> parseInteger(std::string_view value)
    {
        if (value.empty())
            return std::nullopt;
        int        number;
        const auto end    = value.data() + value.size();
        const auto result = std::from_chars(value.data(), end, number);
        if (result.ec != std::errc{} || result.ptr != end)
            return std::nullopt;
        return number;
    }

    std::optional<bool> parseBoolean(std::string_view value)
    {
        if (value == "true")
            return true;
        if (value == "false")
            return false;
        return std::nullopt;
    }

    bool validArgument(const DialogueArgument& argument, const std::string& value)
    {
        if (argument.kind == DialogueArgumentKind::Integer)
            return parseInteger(value).has_value();
        if (argument.kind == DialogueArgumentKind::Boolean)
            return parseBoolean(value).has_value();
        if (argument.kind == DialogueArgumentKind::Text)
            return value.find_first_not_of(" \t\r\n") != std::string::npos;
        const auto& options = argument.options;
        return std::ranges::find(options, value) != options.end();
    }

    void collectOperationIssues(const DialogueOperations&   catalog,
                                const DialogueGraph&        graph,
                                std::vector<DialogueIssue>& issues)
    {
        if (catalog.conditions.empty() && catalog.actions.empty())
            return;

        for (const auto& [id, node] : graph.nodes)
        {
            const auto validate =
                [&](const auto& list, const auto& operations, const std::string& location, bool allowHandoff = false)
            {
                for (const auto& item : list)
                {
                    const auto* operation = findOperation(operations, item.id);
                    if (!operation)
                    {
                        issues.push_back({id, location + " / Unknown callback '" + item.id + "'"});
                        continue;
                    }
                    const auto where = location + " / " + operation->label;
                    if (!operation->returnGraphId.empty())
                    {
                        if (!allowHandoff)
                            issues.push_back({id, where + " needs a terminal choice with one handoff"});
                        allowHandoff = false;
                    }
                    for (const auto& argument : operation->arguments)
                    {
                        const auto found = item.args.find(argument.key);
                        if (found == item.args.end() ? !argument.optional : !validArgument(argument, found->second))
                            issues.push_back({id, where + " / " + argument.label + " is missing or invalid"});
                    }
                    for (const auto& [key, value] : item.args)
                        if (std::ranges::find(operation->arguments, key, &DialogueArgument::key) ==
                            operation->arguments.end())
                            issues.push_back({id, where + " / Unlisted argument '" + key + "'", true});
                }
            };
            validate(node.onEnterActions, catalog.actions, "On entry");
            validate(node.onExitActions, catalog.actions, "On exit");
            for (std::size_t i = 0; i < node.choices.size(); ++i)
            {
                const auto& choice = node.choices[i];
                const auto  where  = "Choice " + std::to_string(i + 1);
                validate(choice.conditions, catalog.conditions, where + " conditions");
                validate(choice.actions, catalog.actions, where + " actions", choice.targetNode.empty());
            }
        }
    }
} // namespace gts::dialogue
