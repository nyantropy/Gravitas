#pragma once
#include "ToolExecutionInputs.h"
#include "EngineGizmoSystem.h"
#include "EngineToolWorldPickerSystem.h"
#include "WorldEditorSession.h"
#include "ToolCommand.h"
#include "GlmConfig.h"
#include "AssetManifest.h"
#include "MaterialResource.h"
#include "MaterialInstanceHandle.h"
#include <optional>
#include <memory>
namespace gts::scene
{
    struct Composition;
}
#include "ColliderGuides.h"
#include "ColliderShape.h"
#include "ECSWorld.h"
#include "GtsModelClipReference.h"
#include "RenderPipeline.h"
#include "EngineToolViewportCameraControl.h"
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>
struct EditorPreviewRenderData;
struct RenderViewportRect;
struct EcsControllerContext;
class GtsModelInstance;
namespace gts
{
    class JobSystem;
}

namespace gts::tools
{
    struct AssetDocument;
    struct AssetPreviewClip
    {
        uint32_t              id;
        std::string           name;
        GtsModelClipReference reference;
        uint32_t              use;
    };

    enum class ClothView : uint32_t;
    struct ClothParameter
    {
        const char* label;
        float assets::ClothSettings::* member;
        float                          maximum;
        float                          step;
    };

    inline constexpr ClothParameter ClothParameters[] = {{"Gravity", &assets::ClothSettings::gravity, 30, 0.1f},
                                                         {"Damping", &assets::ClothSettings::damping, 30, 0.5f},
                                                         {"Stretch", &assets::ClothSettings::stretch, 1000, 0.1f},
                                                         {"Bend", &assets::ClothSettings::bend, 1000, 1},
                                                         {"Anchor", &assets::ClothSettings::attachment, 1000, 5},
                                                         {"Thickness", &assets::ClothSettings::thicknessMm, 50, 0.5f},
                                                         {"Friction", &assets::ClothSettings::friction, 1, 0.05f}};

    struct AssetPreviewPlayback
    {
        // The preview owns these choices until the displayed asset changes.
        std::span<const AssetPreviewClip>       clips;
        uint32_t                                selected        = 0;
        double                                  timeSeconds     = 0;
        float                                   durationSeconds = 0;
        bool                                    playing         = false;
        bool                                    reverse         = false;
        uint32_t                                clothSelection  = 0;
        ClothView                               clothView{};
        float                                   clothShift = 0;
        assets::ClothSettings                   clothSettings{};
        float                                   clothStepMs = 0;
        size_t                                  particles   = 0;
        size_t                                  triangles   = 0;
        std::span<const assets::AppearancePart> parts{};
        std::span<const assets::PartStyle>      styles{};
    };

    class AssetPreviewWorld
    {
        public:
        explicit AssetPreviewWorld(const ToolPreviewInputs& inputs);

        ~AssetPreviewWorld();
        AssetPreviewWorld(const AssetPreviewWorld&)            = delete;
        AssetPreviewWorld& operator=(const AssetPreviewWorld&) = delete;

        void ensure(const EcsControllerContext& context);

        void destroy();
        void clearAsset();

        bool matches(const std::string& manifestPath, const assets::AssetManifest& manifest) const;
        void updateStage(const EcsControllerContext&            ctx,
                         AssetDocument&                         entry,
                         const EngineToolInputCaptureComponent& capture,
                         ToolShellView&                         view,
                         const AssetDocument*                   dragging,
                         std::span<const ToolCommand>           commands);
        void syncSurface(const EcsControllerContext& context, const AssetDocument& doc);
        void syncAsset(const EcsControllerContext&  context,
                       const std::string&           manifestPath,
                       const assets::AssetManifest& manifest);

        void                 syncAppearance(const assets::AssetAppearances&            appearances,
                                            const std::string&                         variant,
                                            std::optional<assets::MaterialColorSource> preview);
        AssetPreviewPlayback playback() const;
        void                 selectClip(uint32_t id);
        void                 showCloth(uint32_t selection, ClothView view, float shift);
        void                 tuneCloth(const assets::ClothSettings& settings, bool reset);
        void                 togglePlayback(bool reverse);
        void                 stepSample(bool reverse);
        void                 seek(double timeSeconds);

        EditorPreviewRenderData buildFrame(EngineToolOrbitCameraState&             cameraState,
                                           float                                   dt,
                                           const RenderViewportRect&               viewport,
                                           std::span<const physics::ColliderShape> colliders,
                                           uint32_t                                colliderHighlight,
                                           JobSystem*                              jobs,
                                           const EngineToolInputCaptureComponent&  inputCapture);

        private:
        struct FramedBounds;

        ToolPreviewInputs                          inputs;
        ECSWorld                                   world;
        RenderPipeline                             renderPipeline;
        ColliderGuides                             colliderGuides;
        Entity                                     cameraEntity = INVALID_ENTITY;
        std::optional<assets::MaterialResource>    previewSurface;
        MaterialInstanceHandle                     surfaceHandle;
        Entity                                     assetEntity = INVALID_ENTITY;
        std::vector<assets::AppearancePart>        parts;
        std::vector<assets::PartStyle>             styles;
        std::string                                variantName;
        std::optional<assets::MaterialColorSource> colorPreview;
        assets::AssetManifest                      currentManifest;
        std::vector<physics::ColliderShape>        previewColliders;
        WorldEditorSession                         stage;
        EngineGizmoSystem                          gizmos;
        EngineToolWorldPickerSystem                picker;
        bool                                       staging = false;
        std::string                                currentManifestPath;
        bool                                       installed = false;
        uint64_t                                   frame     = 0;

        // The entity owns the instance. Its address survives component relocation.
        GtsModelInstance*             animatedModel = nullptr;
        std::vector<AssetPreviewClip> clips;
        std::size_t                   selectedClip = 0;
        // IDs stay unique across replacements and retries in the same tool session.
        uint32_t               nextClipId     = 1;
        bool                   playing        = false;
        uint32_t               clothSelection = 0;
        ClothView              clothView{};
        float                  clothShift = 0;
        bool                   clothDirty = false;
        std::vector<glm::vec3> clothPositions;
        std::vector<glm::vec3> clothTargets;

        void createCamera();

        static FramedBounds framedBounds(const assets::AssetManifest& manifest);

        bool entityAlive(Entity entity) const;
    };
} // namespace gts::tools
