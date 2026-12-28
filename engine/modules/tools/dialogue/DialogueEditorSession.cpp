#include "DialogueEditorSession.h"
#include "DialogueOperations.h"
#include "GtsJsonParser.h"

#include <algorithm>
#include <cmath>
#include <exception>
#include <stdexcept>
#include <tuple>
#include <unordered_set>
#include <utility>

namespace gts::tools
{
    namespace
    {
        std::filesystem::path sourcePath(std::filesystem::path root, const std::filesystem::path& file)
        {
            for (const auto& part : file)
            {
                if (part == "." || part == ".." || part.has_root_path())
                    throw std::invalid_argument("Choose a file inside the dialogue directory");
                root /= part;
                if (std::filesystem::is_symlink(root))
                    throw std::invalid_argument("Choose a path without symbolic links");
            }
            return root;
        }
    } // namespace

    std::size_t DialogueDraft::rows(const dialogue::DialogueNode& node)
    {
        // A continuation can also be the fallback when no choice is visible.
        if (node.choices.empty())
            return 1;
        const bool fallback = !node.nextNode.empty() || node.canContinue();
        return node.choices.size() + (fallback ? 1 : 0);
    }

    float DialogueDraft::height(const dialogue::DialogueNode& node)
    {
        return BodyHeight + RowHeight * static_cast<float>(rows(node));
    }

    void DialogueDraft::editText(std::string& field, const std::string& text)
    {
        // Defer recording until the field loses focus so cancelling also preserves the redo branch.
        if (!beforeTyping)
        {
            originalText = field;
            beforeTyping.emplace(document, presentation, order, selection);
        }
        needsValidation = true;
        field           = text;
        if (field == originalText)
            beforeTyping.reset();
    }

    void DialogueDraft::finishTyping()
    {
        if (beforeTyping)
        {
            history.record(std::move(*beforeTyping));
            beforeTyping.reset();
        }
    }

    bool DialogueDraft::dirty() const
    {
        return !graphRevision || beforeTyping.has_value() || history.dirty();
    }

    bool DialogueDraft::canRestore(bool redo) const
    {
        if (beforeTyping)
            return !redo;
        return history.pending(redo) != nullptr;
    }

    void DialogueDraft::checkpoint()
    {
        finishTyping();
        needsValidation = true;
        marked.reset();
        history.record({document, presentation, order, selection});
    }

    void DialogueDraft::restore(bool redo)
    {
        finishTyping();
        if (!history.pending(redo))
            return;
        // A single snapshot per step swaps sides on undo and redo. Navigation stays local to the view.
        auto& snapshot = history.advance(redo);
        std::swap(document, snapshot.document);
        std::swap(presentation, snapshot.presentation);
        order.swap(snapshot.order);
        marked.reset();
        selection.swap(snapshot.selection);
        needsValidation = true;
    }

    DialogueBranch DialogueDraft::copy() const
    {
        DialogueBranch branch;
        branch.source = document.graph.id;
        branch.mode   = presentation.mode;
        for (const auto& id : order)
        {
            if (marked ? !marked->contains(id) : id != selection)
                continue;
            const auto& cue = presentation.cue(id);
            branch.cards.push_back({document.graph.nodes.at(id), document.positions.at(id), cue});
            branch.stages.try_emplace(cue.stage, presentation.stages.at(cue.stage));
        }
        return branch;
    }

    void DialogueDraft::insertCards(DialogueBranch branch, glm::vec2 size)
    {
        if (branch.cards.empty())
            return;
        auto&                              graph     = document.graph;
        const bool                         sameGraph = branch.source == graph.id;
        std::map<std::string, std::string> ids;
        std::set<std::string>              allocated;
        for (const auto& card : branch.cards)
        {
            const auto& original = card.node.id;
            const auto  prefix   = original.empty() ? std::string("node") : original + "_copy";
            auto        id       = original;
            for (int n = 1; id.empty() || graph.nodes.contains(id) || allocated.contains(id); ++n)
                id = prefix + "_" + std::to_string(n);
            allocated.insert(id);
            ids.emplace(original, id);
        }

        const auto& first  = branch.cards.front();
        auto        offset = (size * .5f - pan) / zoom - first.position - glm::vec2(Width, height(first.node)) * .5f;
        // Keep new cards clear of authored positions, even after manual arrangement.
        for (;;)
        {
            const float previous = offset.y;
            for (const auto& card : branch.cards)
            {
                const auto point = card.position + offset;
                for (const auto& [id, p] : document.positions)
                {
                    if (std::abs(p.x - point.x) < Width + 24 && p.y < point.y + height(card.node) + 24)
                        offset.y = std::max(offset.y, p.y + height(graph.nodes.at(id)) + 24 - card.position.y);
                }
            }
            if (offset.y == previous)
                break;
        }

        checkpoint();
        const auto remap = [&](std::string& target)
        {
            if (target.empty())
                return;
            if (const auto found = ids.find(target); found != ids.end())
                target = found->second;
            else if (!sameGraph)
                target.clear();
        };
        // Keep intentionally distinct stages separate even when their current settings match.
        std::map<int, int> stageIds;
        auto&              stages         = presentation.stages;
        const auto         existingStages = stages.size();
        for (const auto& [index, stage] : branch.stages)
        {
            if (std::cmp_less(index, existingStages) && stages[index] == stage)
                stageIds[index] = index;
            else
            {
                stageIds[index] = static_cast<int>(stages.size());
                stages.push_back(stage);
            }
        }
        const auto firstId = ids.at(first.node.id);
        for (auto& [node, position, cue] : branch.cards)
        {
            const auto& id = ids.at(node.id);
            if (!node.id.empty())
            {
                cue.stage = stageIds.at(cue.stage);
                if (!cue.mode && branch.mode != presentation.mode)
                    cue.mode = branch.mode;
                presentation.nodes.emplace(id, cue);
            }
            node.id = id;
            remap(node.nextNode);
            for (auto& choice : node.choices)
                remap(choice.targetNode);
            order.push_back(id);
            document.positions.emplace(id, position + offset);
            graph.nodes.emplace(id, std::move(node));
        }
        focus(firstId, size);
    }

    void DialogueDraft::rename(const std::string& id)
    {
        auto& graph = document.graph;
        if (selection == id || selection.empty())
            return;
        checkpoint();
        auto node        = graph.nodes.extract(selection);
        node.key()       = id;
        node.mapped().id = id;
        graph.nodes.insert(std::move(node));
        auto position  = document.positions.extract(selection);
        position.key() = id;
        document.positions.insert(std::move(position));
        if (auto cue = presentation.nodes.extract(selection))
        {
            cue.key() = id;
            presentation.nodes.insert(std::move(cue));
        }
        if (graph.startNode == selection)
            graph.startNode = id;
        for (auto& [key, other] : graph.nodes)
        {
            if (other.nextNode == selection)
                other.nextNode = id;
            for (auto& choice : other.choices)
                if (choice.targetNode == selection)
                    choice.targetNode = id;
        }
        std::ranges::replace(order, selection, id);
        selection = id;
    }

    void DialogueDraft::deleteNode()
    {
        auto& graph = document.graph;
        if (selection.empty() || selection == graph.startNode || graph.nodes.size() == 1)
            return;
        checkpoint();
        graph.nodes.erase(selection);
        presentation.nodes.erase(selection);
        document.positions.erase(selection);
        std::erase(order, selection);
        for (auto& [id, node] : graph.nodes)
        {
            if (node.nextNode == selection)
                node.nextNode.clear();
            for (auto& choice : node.choices)
                if (choice.targetNode == selection)
                    choice.targetNode.clear();
        }
        selection.clear();
    }

    void DialogueDraft::arrange(bool preservePositions)
    {
        const auto& graph = document.graph;
        order.clear();
        std::unordered_set<std::string> seen;
        const auto                      enqueue = [&](const std::string& id)
        {
            if (graph.nodes.contains(id) && seen.insert(id).second)
                order.push_back(id);
        };
        enqueue(graph.startNode);
        for (std::size_t i = 0; i < order.size(); ++i)
        {
            const auto& node = graph.nodes.at(order[i]);
            for (const auto& choice : node.choices)
                enqueue(choice.targetNode);
            enqueue(node.nextNode);
        }
        const auto reachable = order.size();
        for (const auto& [id, node] : graph.nodes)
            enqueue(id);
        std::sort(order.begin() + reachable, order.end());

        // Wrap long conversations into reading rows. Keep missing positions below authored cards.
        auto& positions = document.positions;
        float y         = 0;
        if (preservePositions)
        {
            for (const auto& [id, point] : positions)
                y = std::max(y, point.y + height(graph.nodes.at(id)) + 88);
        }
        else
            positions.clear();

        float rowHeight = 0;
        int   column    = 0;
        for (const auto& id : order)
        {
            if (positions.contains(id))
                continue;
            if (column == 4)
            {
                column = 0;
                y += rowHeight + 88;
                rowHeight = 0;
            }
            positions.emplace(id, glm::vec2{column * (Width + 96), y});
            rowHeight = std::max(rowHeight, height(graph.nodes.at(id)));
            ++column;
        }
    }

    bool DialogueDraft::validate(const DialogueToolCatalog& catalog)
    {
        if (needsValidation)
        {
            auto topology = document.graph.topology();
            loops         = std::move(topology.loops);
            issues        = document.graph.linkIssues();
            collectOperationIssues(catalog.operations, document.graph, issues);
            if (presentation.mode == vn::DialogueMode::Ambient)
                for (const auto& [id, index] : loops)
                    issues.push_back({id, "Automatic loop in Ambient speech"});
            if (document.graph.nodes.contains(document.graph.startNode))
                for (const auto& id : topology.unreachable)
                    issues.push_back({id, "Unreachable from the start", true});
            std::ranges::sort(issues,
                              [](const auto& a, const auto& b)
                              {
                                  return std::tie(a.warning, a.nodeId, a.message) <
                                         std::tie(b.warning, b.nodeId, b.message);
                              });
            needsValidation = false;
        }
        return issues.empty() || issues.front().warning;
    }

    void DialogueDraft::fit(glm::vec2 size)
    {
        auto low  = document.positions.begin()->second;
        auto high = low;
        for (const auto& [id, point] : document.positions)
        {
            low  = glm::min(low, point);
            high = glm::max(high, point + glm::vec2(Width, height(document.graph.nodes.at(id))));
        }
        const auto scale = size / (high - low + glm::vec2(136));
        zoom             = std::clamp(std::min(scale.x, scale.y), 0.01f, 1.0f);
        pan              = (size - high * zoom - low * zoom) * 0.5f;
    }

    void DialogueDraft::focus(const std::string& id, glm::vec2 size)
    {
        marked.reset();
        selection        = id.empty() ? order.front() : id;
        const auto& node = document.graph.nodes.at(selection);
        zoom             = 1;
        pan              = (size - glm::vec2(Width, height(node))) * 0.5f - document.positions.at(selection);
    }

    DialogueEditorSession::DialogueEditorSession(std::filesystem::path directory, DialogueToolCatalog inCatalog)
        : catalog(std::move(inCatalog)), root(std::move(directory))
    {
        if (root.has_relative_path() && !root.has_filename())
            root = root.parent_path();
        if (catalog.presentationDirectory.empty())
            catalog.presentationDirectory = root.parent_path() / "presentations";
        if (root.empty())
            error = "No dialogue directory configured";
        else if (std::filesystem::weakly_canonical(root) ==
                 std::filesystem::weakly_canonical(catalog.presentationDirectory))
        {
            root.clear();
            error = "Dialogue and presentation directories must be distinct";
        }
    }

    void DialogueEditorSession::refresh()
    {
        if (root.empty() || !listing.refresh({root}))
            return;

        files.clear();
        for (const auto& path : listing.files())
            files.push_back(path.lexically_relative(root).generic_string());
        // Keep an edited document accessible if its source moves during this session.
        for (const auto& [file, draft] : drafts)
        {
            if (draft.dirty() && std::ranges::find(files, file) == files.end())
                files.push_back(file);
        }
        std::ranges::sort(files);
        if (!std::ranges::binary_search(files, selected))
        {
            selected.clear();
            if (files.empty())
                error = "No dialogue graphs in " + root.string();
            else
                open(files.front());
        }
    }

    void DialogueEditorSession::create(std::string file, const std::string& graphId)
    {
        namespace fs = std::filesystem;
        if (file.ends_with(".json"))
            file.resize(file.size() - 5);
        if (root.empty())
        {
            error = "Configure separate dialogue and presentation directories first";
            return;
        }
        if (file.empty() || file.front() == '/' || file.back() == '/' || file.find("//") != std::string::npos ||
            file.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-./") !=
                std::string::npos)
        {
            error = "Use a relative file name with letters, numbers, dots, _ or -";
            return;
        }
        if (graphId.find_first_not_of(" \t\r\n") == std::string::npos)
        {
            error = "Enter a conversation ID";
            return;
        }

        try
        {
            file += ".json";
            if (drafts.contains(file))
                throw std::invalid_argument("A conversation already uses this file");
            for (const auto& directory : {root, catalog.presentationDirectory})
            {
                if (sourceRevision(sourcePath(directory, file)))
                    throw std::invalid_argument("A graph or presentation already uses this file");
            }
            refresh();
            for (const auto& path : files)
            {
                const auto draft = drafts.find(path);
                const auto id    = draft != drafts.end()
                                       ? draft->second.document.graph.id
                                       : GtsJsonParser::loadFile(root / path).requireNonBlankString("id");
                if (id == graphId)
                    throw std::invalid_argument("Conversation ID already used by " + path);
            }

            if (auto* previous = current())
                previous->finishTyping();
            auto& draft                     = drafts[file];
            auto& graph                     = draft.document.graph;
            graph.id                        = graphId;
            graph.startNode                 = "start";
            graph.nodes[graph.startNode].id = graph.startNode;
            draft.arrange(false);
            draft.selection = graph.startNode;
            files.insert(std::ranges::lower_bound(files, file), file);
            selected = file;
            error.clear();
        }
        catch (const std::exception& failure)
        {
            error = failure.what();
        }
    }

    void DialogueEditorSession::open(const std::string& file, bool reload)
    {
        if (auto* draft = current())
            draft->finishTyping();
        if (reload && current() && !current()->graphRevision)
        {
            drafts.erase(file);
            std::erase(files, file);
            selected.clear();
            error.clear();
            if (!files.empty())
                open(files.front());
            return;
        }
        selected = file;
        error.clear();
        if (!reload && drafts.contains(file))
            return;

        try
        {
            DialogueDraft draft;
            draft.graphRevision = sourceRevision(sourcePath(root, file));
            draft.document   = dialogue::DialogueGraphDocument::load(root / file, dialogue::DialogueReadMode::Editing);
            const auto presentationPath = sourcePath(catalog.presentationDirectory, file);
            draft.presentationRevision  = sourceRevision(presentationPath);
            if (draft.presentationRevision)
            {
                draft.presentation = vn::DialoguePresentation::load(
                    presentationPath, draft.document.graph, dialogue::DialogueReadMode::Editing);
            }
            draft.arrange(true);
            draft.selection = draft.order.front();
            draft.pan -= draft.document.positions.at(draft.selection);
            drafts.insert_or_assign(file, std::move(draft));
        }
        catch (const std::exception& failure)
        {
            error = failure.what();
        }
    }

    void DialogueEditorSession::save()
    {
        auto* draft = current();
        if (!draft)
            return;
        try
        {
            const auto path             = sourcePath(root, selected);
            const auto presentationPath = sourcePath(catalog.presentationDirectory, selected);
            draft->finishTyping();
            if (!draft->validate(catalog))
                return;

            PendingSave graph(path, draft->graphRevision);
            PendingSave presentation(presentationPath, draft->presentationRevision);
            draft->document.save(graph.stagingPath());
            draft->presentation.save(presentation.stagingPath(), draft->document.graph);
            graph.checkSource();
            presentation.checkSource();

            const auto previous =
                draft->presentationRevision ? GtsJsonParser::loadFile(presentationPath) : GtsJsonValue{};
            const auto published = presentation.publish();
            try
            {
                draft->graphRevision = graph.publish();
            }
            catch (const std::exception& failure)
            {
                try
                {
                    if (sourceRevision(presentationPath) != published)
                        throw std::runtime_error("Presentation changed after publication");
                    if (draft->presentationRevision)
                    {
                        GtsJsonParser::replaceFile(presentationPath, previous);
                        draft->presentationRevision = sourceRevision(presentationPath);
                    }
                    else
                        std::filesystem::remove(presentationPath);
                }
                catch (const std::exception& recovery)
                {
                    throw std::runtime_error(std::string(failure.what()) + ". Could not restore " +
                                             presentationPath.string() + " / " + recovery.what());
                }
                throw;
            }
            draft->presentationRevision = published;
            draft->history.markSaved();
            error.clear();
        }
        catch (const std::exception& failure)
        {
            error = failure.what();
        }
    }

    bool DialogueEditorSession::dirty(const std::string& file) const
    {
        const auto found = drafts.find(file);
        return found != drafts.end() && found->second.dirty();
    }

    DialogueDraft* DialogueEditorSession::current()
    {
        const auto found = drafts.find(selected);
        return found == drafts.end() ? nullptr : &found->second;
    }
} // namespace gts::tools
