#include "GtsRenderStage.h"
#include <utility>

#include <vulkan/vulkan.h>
#include <string>

const std::string& GtsRenderStage::getName() const
{
    return stageName;
}

GtsRenderStage::~GtsRenderStage() = default;

GtsRenderStage::GtsRenderStage(std::string name) : stageName(std::move(name)) {}
