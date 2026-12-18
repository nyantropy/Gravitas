#pragma once

#include "GtsModelFrameData.h"

class ECSWorld;
class IResourceProvider;

GtsModelFrameData extractModelFrame(ECSWorld&          world,
                                    view_id_type       camera,
                                    IResourceProvider* resources,
                                    const glm::mat4&   view = glm::mat4(1));
