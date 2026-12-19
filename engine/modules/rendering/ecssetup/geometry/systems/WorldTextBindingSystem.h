#pragma once

#include "RenderingControllerContext.h"
#include <vector>
#include "ECSControllerSystem.h"
#include "WorldTextComponent.h"
#include "WorldTextRuntimeComponent.h"
#include "BoundsComponent.h"
#include "MaterialReferenceComponent.h"
#include "MeshGpuComponent.h"
#include "TransformComponent.h"
#include "GlyphLayoutEngine.h"
#include "GtsStaticVertex.h"
#include "GtsGeometryMetadata.h"
#include "ECSWorld.h"
#include "GeometryBindingLifecycle.h"
#include "TransformDirtyHelpers.h"

class WorldTextBindingSystem : public ECSControllerSystem
{
    public:
    void update(const EcsControllerContext& ctx) override;

    private:
    static void cacheDescriptor(WorldTextRuntimeComponent& runtime, const WorldTextComponent& text);

    static void cleanupTextMesh(ECSWorld&                      world,
                                ECSWorld::EntityCommandBuffer& commands,
                                Entity                         entity,
                                WorldTextRuntimeComponent&     runtime,
                                const WorldTextComponent&      text);
};
