#pragma once

#include "BitmapFont.h"
#include "ECSWorld.h"
#include "GeometryBindingLifecycle.h"
#include "IResourceProvider.h"
#include "MaterialReferenceComponent.h"
#include "MaterialRuntime.h"
#include "WorldTextComponent.h"
#include "WorldTextRuntimeComponent.h"

namespace gts::rendering
{
    MaterialInstance makeWorldTextMaterialInstance(MaterialRuntime&          runtime,
                                                   const WorldTextComponent& text,
                                                   texture_id_type           atlasTexture);

    bool writeMaterialReference(ECSWorld&                      world,
                                ECSWorld::EntityCommandBuffer& commands,
                                Entity                         entity,
                                MaterialInstanceHandle         material);

    void cleanupWorldTextMaterialBinding(ECSWorld&                      world,
                                         Entity                         entity,
                                         WorldTextRuntimeComponent&     runtime,
                                         ECSWorld::EntityCommandBuffer& commands);

    void syncWorldTextMaterialBinding(ECSWorld&                      world,
                                      Entity                         entity,
                                      IResourceProvider*             resources,
                                      ECSWorld::EntityCommandBuffer& commands);
} // namespace gts::rendering
