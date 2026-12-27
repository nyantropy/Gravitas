#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "ToolWorkspace.h"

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

    enum class ToolCommandType
    {
        SetWorkspace,
        ToggleCameraGuides,
        ToggleColliderGuides,
        HighlightCollider,
        EditCollider,
        SetColliderSource,
        SaveAssetColliders,
        RevertAssetColliders,
        LoadScene,
        ShowHierarchy,
        CreateGroup,
        DuplicateNode,
        RenameNode,
        ReparentNode,
        SetLocalTransform,
        PlacePrefab,
        SwitchDocument,
        Playtest,
        NameAttachment,
        EditSource,
        SelectEntity,
        FilterHierarchy,
        HierarchyPage,
        SetGizmoMode,
        ToggleSnap,
        Undo,
        Redo,
        PlaceAsset,
        NewDocument,
        NameDocument,
        RemoveNode,
        SaveDocument,
        LoadDocument,
        OpenParticleEffect,
        FilterAssets,
        SelectAsset,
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
        NewParticleEffect,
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
