#pragma once

#include <optional>
#include <string>
#include <vector>

#include "GlmConfig.h"
#include "MaterialInstanceHandle.h"

struct EcsControllerContext;

// gameplay-facing description of a static mesh entity
// contains only the asset path — no GPU handles, no pre-computed data
// StaticMeshBindingSystem reads this and drives MeshGpuComponent
// pair with MaterialReferenceComponent for renderer material state
struct StaticMeshComponent
{
    std::string meshPath;
    // When true, cooked submesh material references are resolved and used per draw range.
    // The default preserves legacy entity-level material overrides for direct mesh usage.
    bool useMeshMaterials = false;
    // With mesh materials, tint each submesh's own base color texture without lighting.
    std::optional<glm::vec4> unlitTint;

    bool operator==(const StaticMeshComponent&) const = default;
};

namespace gts::rendering
{
    std::vector<MaterialInstanceHandle> preloadStaticMesh(const EcsControllerContext& ctx, const StaticMeshComponent& mesh);
}
