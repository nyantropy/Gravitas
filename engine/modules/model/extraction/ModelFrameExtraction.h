#pragma once

#include "GtsModelFrameData.h"
#include "AssetTypes.h"

class ECSWorld;
class IResourceProvider;

gts::rendering::AssetBounds modelWorldBounds(const GtsModelDraw& draw);
gts::rendering::AssetBounds modelWorldBounds(const GtsSkinnedDraw& draw);

GtsModelFrameData extractModelFrame(ECSWorld&          world,
                                    view_id_type       camera,
                                    IResourceProvider* resources,
                                    const glm::mat4&   view = glm::mat4(1));
