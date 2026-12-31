#pragma once

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <variant>
#include <vector>
#include "EditHistory.h"
#include "MarkerToolCatalog.h"
#include "EngineToolViewportCameraControl.h"
#include "SceneComposition.h"
#include "SourceFile.h"
#include "WorldObjectTree.h"

namespace gts::tools
{
    struct TransformEdit
    {
        TransformComponent before;
        TransformComponent after;
    };
    struct SourceEdit
    {
        scene::NodeSource before;
        scene::NodeSource after;
    };
    struct ColliderEdit
    {
        scene::ColliderOverride before;
        scene::ColliderOverride after;
        uint32_t                previousSelection = 0;
        uint32_t                selection         = 0;
    };
    struct NameEdit
    {
        std::string before, after;
    };
    struct GroupEdit
    {
        std::string                name;
        std::optional<scene::Node> sibling;
    };
    struct SubtreeEdit
    {
        scene::Node node;
        bool        adding;
    };

    // Ordered undo restores sibling indices even when a replacement gets a new entity.
    // Named paths also survive moves that change indices in an ancestor.
    using NodePath = std::vector<std::string>;
    struct RelocationEdit
    {
        NodePath      destination;
        TransformEdit transform;
    };
    struct DocumentEdit
    {
        scene::Composition    before, after;
        NodePath              previous, selection;
        std::vector<NodePath> previousRoots{};
    };
    struct CompositionEdit
    {
        NodePath              path;
        std::optional<size_t> liveTarget;
        std::variant<TransformEdit,
                     SourceEdit,
                     ColliderEdit,
                     SubtreeEdit,
                     GroupEdit,
                     NameEdit,
                     RelocationEdit,
                     DocumentEdit>
                    change;
        std::size_t siblingIndex = 0;
    };

    struct CompositionDocument
    {
        scene::Composition              content;
        std::filesystem::path           path;
        std::optional<SourceRevision>   revision;
        bool                            sceneFile      = false;
        bool                            creating       = false;
        bool                            refreshPreview = false;
        std::string                     fileName;
        std::string                     openedName;
        ObjectTreeBookmark              bookmark;
        NodePath                        selection;
        std::vector<NodePath>           selectedRoots;
        std::map<std::string, NodePath> effectTargets;
        void                            redirectTargets(const NodePath& from, const std::optional<NodePath>& to);
        EngineToolOrbitCameraState      camera;
        EditHistory<CompositionEdit>    history;
        bool                            dirty() const;
        void                            save(const MarkerToolCatalog& catalog);
        static void                     validate(const scene::Composition& content, const MarkerToolCatalog& catalog);
        static MarkerTarget             target(const scene::Node* node);
    };
} // namespace gts::tools
