#include "Uuid.h"
#include "DialogueGraphDocument.h"

#include <algorithm>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include "GtsJsonParser.h"
#include "GtsJsonValue.h"

namespace gts::dialogue
{
    namespace
    {
        constexpr int GraphVersion = 2;

        template <typename Operation>
        void readOperations(const GtsJsonValue& source, std::string_view key, std::vector<Operation>& operations)
        {
            if (!source.find(key))
                return;

            for (const auto& entry : source.requireArray(key))
            {
                entry.requireOnlyKeys({"id", "args"});
                auto& operation = operations.emplace_back();
                operation.id    = entry.requireNonBlankString("id");
                for (const auto& [name, value] : entry.objectOrEmpty("args"))
                {
                    if (name.find_first_not_of(" \t\r\n") == std::string::npos || !value.isString())
                        throw std::invalid_argument(operation.id + " requires named string arguments");
                    operation.args.emplace(name, value.asString());
                }
            }
        }

        template <typename Operation>
        void writeOperations(GtsJsonValue& target, std::string_view key, const std::vector<Operation>& operations)
        {
            if (operations.empty())
                return;

            GtsJsonValue::Array entries;
            for (const auto& operation : operations)
            {
                GtsJsonValue entry = GtsJsonValue::Object{{"id", operation.id}};
                if (!operation.args.empty())
                {
                    GtsJsonValue::Object args(operation.args.begin(), operation.args.end());
                    std::ranges::sort(args, {}, &GtsJsonValue::Object::value_type::first);
                    entry.set("args", std::move(args));
                }
                entries.push_back(std::move(entry));
            }
            target.set(key, std::move(entries));
        }

        DialogueGraphDocument readDocument(const GtsJsonValue& json, DialogueReadMode mode = DialogueReadMode::Playback)
        {
            if (json.requireInt32("version") != GraphVersion)
                throw std::invalid_argument("Unsupported dialogue graph version");
            json.requireOnlyKeys({"version", "assetId", "id", "startNode", "nodes", "editor"});

            DialogueGraphDocument document;
            document.graph.assetId = json.requireNonBlankString("assetId");
            if (!Uuid::valid(document.graph.assetId))
                throw std::invalid_argument("Invalid dialogue asset UUID");
            auto& graph     = document.graph;
            graph.id        = json.requireNonBlankString("id");
            graph.startNode = json.requireNonBlankString("startNode");
            for (const auto& entry : json.requireArray("nodes", 1))
            {
                const auto& id            = entry.requireNonBlankString("id");
                const auto [it, inserted] = graph.nodes.try_emplace(id);
                if (!inserted)
                    throw std::invalid_argument("Duplicate dialogue node '" + id + "'");

                auto& node = it->second;
                node.id    = id;
                try
                {
                    entry.requireOnlyKeys(
                        {"id", "speaker", "text", "nextNode", "choices", "onEnterActions", "onExitActions", "end"});
                    if (entry.find("speaker"))
                        node.speaker = entry.requireString("speaker");
                    if (entry.find("text"))
                        node.text = entry.requireString("text");
                    if (entry.find("nextNode"))
                        node.nextNode = entry.requireString("nextNode");
                    node.end = entry.boolOr("end", false);
                    readOperations(entry, "onEnterActions", node.onEnterActions);
                    readOperations(entry, "onExitActions", node.onExitActions);

                    if (entry.find("choices"))
                    {
                        for (const auto& option : entry.requireArray("choices"))
                        {
                            option.requireOnlyKeys({"text", "targetNode", "conditions", "actions"});
                            auto& choice = node.choices.emplace_back();
                            choice.text  = option.requireString("text");
                            if (option.find("targetNode"))
                                choice.targetNode = option.requireString("targetNode");
                            readOperations(option, "conditions", choice.conditions);
                            readOperations(option, "actions", choice.actions);
                        }
                    }
                    if (node.end && (!node.nextNode.empty() || !node.choices.empty()))
                        throw std::invalid_argument("An immediate end cannot have outgoing links or choices");
                }
                catch (const std::invalid_argument& error)
                {
                    throw std::invalid_argument("Dialogue node '" + id + "': " + error.what());
                }
            }

            // Resolve links only after all nodes are known, including forward references and loops.
            if (mode == DialogueReadMode::Playback)
            {
                const auto issues = graph.linkIssues();
                if (!issues.empty())
                {
                    const auto& issue = issues.front();
                    throw std::invalid_argument(issue.nodeId.empty() ? issue.message
                                                                     : issue.nodeId + " / " + issue.message);
                }
            }

            if (json.find("editor"))
            {
                const auto& editor = json.requireObject("editor");
                editor.requireOnlyKeys({"positions"});
                for (const auto& [id, value] : editor.objectOrEmpty("positions"))
                {
                    if (!graph.nodes.contains(id))
                        throw std::invalid_argument("Position for unknown dialogue node '" + id + "'");
                    if (!value.isArray() || value.asArray().size() != 2)
                        throw std::invalid_argument("Expected [x, y] for dialogue node '" + id + "'");
                    const auto x = value.asArray()[0].tryFloat();
                    const auto y = value.asArray()[1].tryFloat();
                    if (!x || !y)
                        throw std::invalid_argument("Invalid position for dialogue node '" + id + "'");
                    document.positions.try_emplace(id, *x, *y);
                }
            }
            return document;
        }
    } // namespace

    DialogueGraphDocument DialogueGraphDocument::load(const std::filesystem::path& path, DialogueReadMode mode)
    {
        try
        {
            return readDocument(GtsJsonParser::loadFile(path), mode);
        }
        catch (const std::invalid_argument& error)
        {
            throw std::invalid_argument(path.string() + ": " + error.what());
        }
    }

    void DialogueGraphDocument::save(const std::filesystem::path& path) const
    {
        std::vector<const DialogueNode*> ordered;
        ordered.reserve(graph.nodes.size());
        for (const auto& [id, node] : graph.nodes)
        {
            if (id != node.id)
                throw std::invalid_argument("Dialogue node key '" + id + "' differs from its ID '" + node.id + "'");
            ordered.push_back(&node);
        }
        std::ranges::sort(ordered, {}, &DialogueNode::id);

        GtsJsonValue::Array nodes;
        for (const auto* node : ordered)
        {
            GtsJsonValue entry = GtsJsonValue::Object{{"id", node->id}};
            if (!node->speaker.empty())
                entry.set("speaker", node->speaker);
            if (!node->text.empty())
                entry.set("text", node->text);
            if (!node->nextNode.empty())
                entry.set("nextNode", node->nextNode);
            if (node->end)
                entry.set("end", true);
            writeOperations(entry, "onEnterActions", node->onEnterActions);
            writeOperations(entry, "onExitActions", node->onExitActions);
            if (!node->choices.empty())
            {
                GtsJsonValue::Array choices;
                for (const auto& choice : node->choices)
                {
                    GtsJsonValue option = GtsJsonValue::Object{{"text", choice.text}};
                    if (!choice.targetNode.empty())
                        option.set("targetNode", choice.targetNode);
                    writeOperations(option, "conditions", choice.conditions);
                    writeOperations(option, "actions", choice.actions);
                    choices.push_back(std::move(option));
                }
                entry.set("choices", std::move(choices));
            }
            nodes.push_back(std::move(entry));
        }

        GtsJsonValue json = GtsJsonValue::Object{{"version", GraphVersion},
                                                 {"assetId", graph.assetId},
                                                 {"id", graph.id},
                                                 {"startNode", graph.startNode},
                                                 {"nodes", std::move(nodes)}};
        if (!positions.empty())
        {
            GtsJsonValue::Object layout;
            for (const auto& [id, position] : positions)
                layout.emplace_back(id, GtsJsonValue::Array{position.x, position.y});
            json.set("editor", GtsJsonValue::Object{{"positions", std::move(layout)}});
        }

        // Apply the same structural checks to edited and loaded documents before replacing the file.
        readDocument(json);
        GtsJsonParser::replaceFile(path, json);
    }
} // namespace gts::dialogue
