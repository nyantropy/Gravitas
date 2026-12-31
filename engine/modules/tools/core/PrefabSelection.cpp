#include "PrefabSelection.h"
#include "WorldEditorSession.h"
#include "ToolCommand.h"
#include "EngineToolStateComponent.h"
#include "GtsPaths.h"
#include "SourceFile.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>
#include "TransformMatrixHelpers.h"

namespace gts::tools
{
    std::vector<scene::Node>& branchAt(scene::Composition& content, const NodePath& path)
    {
        auto* branch = &content.children;
        for (const auto& name : path)
        {
            const auto node = std::ranges::find(*branch, name, &scene::Node::name);
            if (node == branch->end() || std::holds_alternative<scene::PrefabReference>(node->source))
                throw std::runtime_error("Choose an editable parent in this document");
            branch = &node->children;
        }
        return *branch;
    }

    TransformComponent localPose(const glm::mat4& matrix)
    {
        TransformComponent local;
        if (!transform::decomposeMatrixToTransform(matrix, local))
            throw std::runtime_error("Cannot invert the parent transform");
        const auto rebuilt = local.getModelMatrix();
        for (int i = 0; i < 4; ++i)
            if (!glm::all(glm::lessThanEqual(glm::abs(rebuilt[i] - matrix[i]), glm::vec4(.0001f))))
                throw std::runtime_error("This operation would require shear");
        return local;
    }

    PrefabSelection::PrefabSelection(const CompositionDocument& document, const assets::AssetCatalog& catalog)
        : paths(document.selectedRoots)
    {
        if (paths.empty() && !document.selection.empty())
            paths.push_back(document.selection);
        if (paths.empty())
            throw std::runtime_error("Select objects from the active document");
        parent = paths.front();
        parent.pop_back();
        for (const auto& path : paths)
            parent.resize(std::mismatch(parent.begin(), parent.end(), path.begin(), path.end()).first - parent.begin());

        for (const auto& path : paths)
        {
            auto*     branch = &document.content.children;
            glm::mat4 matrix(1);
            for (size_t i = 0; i < path.size(); ++i)
            {
                const auto node = std::ranges::find(*branch, path[i], &scene::Node::name);
                if (node == branch->end())
                    throw std::runtime_error("Selection changed. Select the objects again");
                if (i >= parent.size())
                    matrix *= node->local.getModelMatrix();
                if (i + 1 == path.size())
                {
                    if (std::ranges::find(definition.children, node->name, &scene::Node::name) !=
                        definition.children.end())
                        throw std::runtime_error("Rename duplicate selection: " + node->name);
                    auto& copy = definition.children.emplace_back(*node);
                    if (path.size() > parent.size() + 1)
                        copy.local = localPose(matrix);
                }
                branch = &node->children;
            }
        }
        if (definition.children.size() == 1)
            marker = std::exchange(definition.children.front().marker, std::nullopt);
        if (!definition.markers(glm::mat4(1)).empty())
            throw std::runtime_error("Keep markers in their definition. Select one marked visual at a time");
        const auto bounds = definition.visualBounds(catalog);
        pivots[1]         = (bounds.min + bounds.max) * .5f;
        pivots[0]         = {pivots[1].x, bounds.min.y, pivots[1].z};
        pivots[2]         = definition.children.back().local.position;
    }

    void WorldEditorSession::saveSelection(const EcsControllerContext& ctx,
                                           EngineToolStateComponent&   state,
                                           const ToolCommand&          command)
    {
        const auto&               target = command.target;
        const bool                unique = target.purpose == CreatePurpose::Unique;
        const bool                unpack = command.type == ToolCommandType::Unpack;
        scene::CompositionLibrary library(GtsPaths::getProjectRoot() / "resources");
        PrefabSelection           selected(*draft, library.catalog());
        auto&                     definition = selected.definition;
        scene::Node               link;
        DocumentEdit edit{draft->content, draft->content, draft->selection, selected.parent, draft->selectedRoots};
        if (unique || unpack)
        {
            if (selected.paths.size() != 1)
                throw std::runtime_error("Select one linked placement");
            link                  = definition.children.front();
            link.marker           = selected.marker;
            const auto* reference = std::get_if<scene::PrefabReference>(&link.source);
            if (!reference)
                throw std::runtime_error("Select a linked placement");
            definition = *reference->definition;
            if (unpack)
            {
                if (definition.marker || !definition.markers(glm::mat4(1)).empty())
                    throw std::runtime_error("Unpacking would move markers outside their definition");
                auto& siblings = branchAt(edit.after, selected.parent);
                auto& group    = *std::ranges::find(siblings, link.name, &scene::Node::name);
                group.source   = std::monostate{};
                group.children = std::move(definition.children);
                edit.selection.push_back(link.name);
                CompositionDocument::validate(edit.after, *markerCatalog);
                CompositionEdit action;
                action.change = std::move(edit);
                apply(ctx, action, true, state);
                record(std::move(action));
                return;
            }
        }
        else
        {
            link.name = target.name;
            if (selected.marker)
            {
                if (command.index != 2)
                    throw std::runtime_error("Use the object pivot to preserve the marker");
                link.local                        = definition.children.front().local;
                definition.children.front().local = {};
                link.marker                       = selected.marker;
            }
            else
            {
                if (command.index >= selected.pivots.size())
                    throw std::runtime_error("Choose a pivot for the prefab");
                link.local.position = selected.pivots[command.index];
                for (auto& child : definition.children)
                    child.local.position -= link.local.position;
            }
        }
        const auto path = target.destination();
        if (target.id == draft->fileName ||
            library.catalog().entries().contains({assets::AssetKind::Prefab, target.id}))
            throw std::runtime_error("Choose a new prefab ID");
        definition.name = target.name;
        definition.id   = target.id;
        if (definition.references(target.id) || (!draft->sceneFile && definition.references(draft->content.id)))
            throw std::runtime_error("Circular prefab references are not allowed");
        CompositionDocument::validate(definition, *markerCatalog);
        PendingSave save(path, std::nullopt);
        definition.save(save.stagingPath());
        auto resolved = library.load(save.stagingPath());
        if (!unique && !command.boolValue)
        {
            save.publish();
            state.status = "Created " + target.name;
            return;
        }
        link.source = scene::PrefabReference{target.id, std::move(resolved)};
        if (!unique)
            for (auto path : selected.paths)
            {
                const auto name = path.back();
                path.pop_back();
                auto&      siblings = branchAt(edit.after, path);
                const auto found    = std::ranges::find(siblings, name, &scene::Node::name);
                if (found == siblings.end())
                    throw std::runtime_error("Selection changed");
                siblings.erase(found);
            }
        auto& siblings = branchAt(edit.after, selected.parent);
        if (!unique && std::ranges::find(siblings, link.name, &scene::Node::name) != siblings.end())
            throw std::runtime_error("Duplicate placement name " + link.name);
        edit.selection.push_back(link.name);
        if (unique)
            *std::ranges::find(siblings, link.name, &scene::Node::name) = std::move(link);
        else
            siblings.push_back(std::move(link));
        CompositionDocument::validate(edit.after, *markerCatalog);
        CompositionEdit action;
        action.change = std::move(edit);
        apply(ctx, action, true, state);
        try
        {
            save.publish();
        }
        catch (...)
        {
            apply(ctx, action, false, state);
            throw;
        }
        record(std::move(action));
        state.status = "Created " + target.name + "  |  Save the parent to persist this placement";
    }
} // namespace gts::tools
