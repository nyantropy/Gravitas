#pragma once

#include <cstddef>
#include <filesystem>
#include <set>
#include <cstdint>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "ToolWorkspace.h"

namespace gts::physics
{
    enum class ColliderRole;
}

namespace gts::tools
{
    enum class ColliderSource : uint32_t
    {
        Asset,
        ReadOnly,
        Inherit,
        Override,
        Disabled,
        Volume
    };

    enum class ColliderAction : uint32_t
    {
        Choose,
        Fit,
        Duplicate,
        Remove
    };

    struct ColliderGeometry
    {
        bool                  add;
        uint32_t              choice;
        physics::ColliderRole role;
    };

    struct ColliderNumber
    {
        enum class Field
        {
            Offset,
            RotationDegrees,
            Size,
            Radius,
            Height
        };

        Field field;
        int   axis;
        float value;
    };

    using ColliderChange =
        std::variant<ColliderAction, ColliderGeometry, physics::ColliderRole, ColliderNumber, ColliderSource>;

    enum class ToolCommandType
    {
        SetWorkspace,
        ToggleOverlay,
        ToggleAssetColliders,
        HighlightCollider,
        EditCollider,
        SetColliderSource,
        CloseDocument,
        AssignSurface,
        EditSurface,
        EditTexture,
        PreviewSurface,
        SaveModelAs,
        SaveAsset,
        RevertAsset,
        LoadScene,
        ReloadScene,
        ResizePane,
        ToggleViewport,
        ToggleProject,
        AddNode,
        AttachEffect,
        EditViewport,
        EditMarker,
        GroupNode,
        DuplicateNode,
        RenameDocument,
        RenameNode,
        ReparentNode,
        SetLocalTransform,
        NameAttachment,
        EditSource,
        SelectEntity,
        ToggleObject,
        FilterHierarchy,
        HierarchyPage,
        FrameSelection,
        SetGizmoMode,
        ToggleSnap,
        Undo,
        Redo,
        PlaceAsset,
        EditPrefab,
        RemoveNode,
        SaveDocument,
        LoadDocument,
        OpenParticleEffect,
        FilterAssets,
        SelectAsset,
        SelectAppearance,
        PreviewColor,
        SelectMaterial,
        NewAppearance,
        DuplicateAppearance,
        RenameAppearance,
        DeleteAppearance,
        SetAppearanceColor,
        SetMaterialColor,
        SetPartVisible,
        SetMaterialVisible,
        ResetVisibility,
        SelectAssetClip,
        ShowAssetCloth,
        SetAssetClothView,
        ShiftAssetCloth,
        EnableAssetCloth,
        ResetAssetCloth,
        TuneAssetCloth,
        ToggleAssetPlayback,
        StepAssetPreview,
        SeekAssetPreview,
        RequestCreate,
        SaveSelection,
        Unpack,
        CreateResource,
        SaveParticleEffectAs,
        SaveParticleEffect,
        ReloadParticleEffect,
        ToggleParticlePlayback,
        RestartParticlePreview,
        AddEmitter,
        DuplicateEmitter,
        RenameEmitter,
        RemoveEmitter,
        SelectEmitter,
        SelectModule,
        EditProperty
    };

    enum class CreatePurpose
    {
        Standalone,
        AttachEffect,
        Extract,
        Unique,
        CopyPrefab,
        CopyMaterial,
        AssignMaterial,
        SaveWorld,
        Reimport
    };
    enum class ResourceType
    {
        Prefab,
        Effect,
        Material,
        Folder,
        Model,
        Texture
    };
    struct ResourceTarget
    {
        ResourceType          type = ResourceType::Prefab;
        std::string           name;
        std::string           id;
        std::filesystem::path folder;
        CreatePurpose         purpose = CreatePurpose::Standalone;
        std::filesystem::path source;
        std::string           textureRole = "base-color";
        std::filesystem::path destination(const std::set<std::filesystem::path>& reserved = {}) const;
    };

    struct ToolCommand
    {
        ToolCommand() = default;

        ToolCommand(ToolCommandType inType);

        ToolCommand(ToolCommandType inType, ToolWorkspace inWorkspace);

        ToolCommandType type      = ToolCommandType::SetWorkspace;
        ToolWorkspace   workspace = ToolWorkspace::World;
        std::string     value;
        size_t          index      = 0;
        bool            boolValue  = false;
        int32_t         intValue   = 0;
        uint32_t        uintValue  = 0;
        float           floatValue = 0.0f;
        ColliderChange  collider{};
        ResourceTarget  target;
    };

    class ToolCommandQueue
    {
        public:
        void push(ToolCommand command);

        std::vector<ToolCommand> consume();

        private:
        std::vector<ToolCommand> commands;
    };
} // namespace gts::tools
