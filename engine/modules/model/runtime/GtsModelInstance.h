#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "Appearance.h"
#include "GlmConfig.h"
#include "GtsModelHandle.h"
#include "GtsModelCloth.h"
#include "GtsModelDiagnostic.h"
#include "GtsAnimationOccurrence.h"
#include "GtsModelMaterialSlot.h"
#include "MaterialInstanceHandle.h"

struct GtsRealizedModel;
class GtsRealizedModelMaterials;
struct GtsSkinPalette;
class IResourceProvider;
struct GtsModelExtractionResult;
struct GtsClothDeformation;
namespace gts::rendering
{
    class MaterialRuntime;
}

struct GtsModelMaterialBinding
{
    GtsModelMaterialSlot   slot;
    MaterialInstanceHandle material;
    std::string            sourceName;
};

struct GtsModelInstanceStatus
{
    std::vector<GtsModelDiagnostic> diagnostics;
    bool                            succeeded() const;
};

class GtsModelInstanceRuntime;

// One mutable occurrence. No world transform: the entity's TransformComponent remains authoritative.
class GtsModelInstance
{
    public:
    ~GtsModelInstance();
    GtsModelInstance(const GtsModelInstance&)            = delete;
    GtsModelInstance& operator=(const GtsModelInstance&) = delete;

    std::span<const gts::assets::AppearancePart> appearanceParts() const;
    std::span<const gts::assets::PartStyle> setAppearance(const gts::assets::AssetAppearances&            appearances,
                                                          const std::string&                              variant = {},
                                                          std::optional<gts::assets::MaterialColorSource> preview = {});

    const GtsModelHandle&                   model() const;
    std::span<const GtsAnimationOccurrence> animationOccurrences() const;
    GtsAnimationOccurrenceReference         animationOccurrence(uint32_t use) const;
    std::vector<GtsModelMaterialBinding>    materialBindings() const;
    std::span<const GtsModelCloth>          clothGarments() const;
    bool                                    garmentVisible(uint32_t garment) const;
    void                                    sampleClothTargets(uint32_t garment, std::span<glm::vec3> positions) const;
    void setClothSurface(uint32_t garment, std::span<const glm::vec3> targets, std::span<const glm::vec3> positions);
    void clearClothSurface(uint32_t garment);
    std::optional<GtsModelMaterialSlot>  materialSlot(uint32_t occurrenceIndex, uint32_t primitiveIndex) const;
    [[nodiscard]] GtsModelInstanceStatus setMaterialOverride(MaterialInstanceHandle   material,
                                                             std::weak_ptr<const int> runtimeScope);
    [[nodiscard]] GtsModelInstanceStatus setMaterialOverride(GtsModelMaterialSlot     slot,
                                                             MaterialInstanceHandle   material,
                                                             std::weak_ptr<const int> runtimeScope);
    void                                 clearMaterialOverride();
    void                                 clearMaterialOverride(GtsModelMaterialSlot slot);
    void                                 clearMaterialOverrides();

    [[nodiscard]] GtsModelInstanceStatus
    play(uint32_t use, GtsModelClipReference reference, GtsPlaybackOptions options = {});
    [[nodiscard]] GtsModelInstanceStatus seek(uint32_t use, double timeSeconds);
    [[nodiscard]] GtsModelInstanceStatus stepSample(uint32_t use, bool reverse);
    [[nodiscard]] GtsModelInstanceStatus stop(uint32_t use);
    [[nodiscard]] GtsModelInstanceStatus updateAnimations(double deltaSeconds);

    private:
    friend class GtsModelInstanceRuntime;
    friend GtsModelExtractionResult extractModelRenderState(std::shared_ptr<const GtsModelInstance> instance,
                                                            const glm::mat4&                        worldTransform,
                                                            gts::rendering::MaterialRuntime&        materials,
                                                            IResourceProvider*                      resources);
    GtsModelInstance(GtsModelHandle                                   model,
                     std::shared_ptr<const GtsRealizedModel>          geometry,
                     std::shared_ptr<const GtsRealizedModelMaterials> materials);
    const std::shared_ptr<const GtsRealizedModel>&          geometry() const;
    const std::shared_ptr<const GtsRealizedModelMaterials>& materials() const;
    bool                                                    worldMaterialsValid() const;
    // Explicit resource binding indices; no assumed palette-array ordering.
    const GtsSkinPalette*  palette(uint32_t skinBindingIndex) const;
    MaterialInstanceHandle materialFor(uint32_t occurrenceIndex, uint32_t primitiveIndex) const;
    GtsModelInstanceStatus rebindMaterials(std::shared_ptr<const GtsRealizedModelMaterials> materials);
    struct MaterialOverride
    {
        MaterialInstanceHandle   material;
        std::weak_ptr<const int> runtimeLifetime;
    };
    struct SlotOverride
    {
        GtsModelMaterialSlot slot;
        MaterialOverride     replacement;
    };
    bool                   ownsMaterialSlot(const GtsModelMaterialSlot& slot) const;
    bool                   materialSlotMatchesPrimitive(const GtsModelMaterialSlot& slot,
                                                        uint32_t                    geometryIndex,
                                                        uint32_t                    primitiveIndex) const;
    bool                   validOverride(const MaterialOverride& replacement) const;
    GtsModelInstanceStatus initialize();
    GtsModelInstanceStatus commitPose(GtsAnimationOccurrence&& next);
    void                   publishPose(GtsAnimationOccurrence&& next);
    GtsModelInstanceStatus sampleClip(GtsAnimationOccurrence next, double timeSeconds);
    GtsModelInstanceStatus evaluatePalettes(GtsAnimationOccurrence& occurrence) const;
    GtsModelInstanceStatus
    failure(const std::string& code, const std::string& message, std::optional<uint32_t> use = {}) const;

    std::vector<gts::assets::PartStyle>              partStyles;
    std::vector<MaterialInstanceHandle>              assignedMaterials;
    GtsModelHandle                                   resource;
    std::shared_ptr<const GtsRealizedModel>          realized;
    std::shared_ptr<const GtsRealizedModelMaterials> materialSet;
    std::optional<MaterialOverride>                  materialOverride;
    std::vector<SlotOverride>                        slotOverrides;
    std::vector<GtsAnimationOccurrence>              occurrences; // Sized once; updates preserve occurrence addresses.
    std::vector<std::shared_ptr<const GtsClothDeformation>> clothSurfaces;
    std::shared_ptr<const int>                              lifetime;
};
