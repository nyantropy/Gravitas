#include "GtsRenderStage.h"
#include <utility>

#include <vulkan/vulkan.h>
#include <string>

const std::string& GtsRenderStage::getName() const
{
    return stageName;
}

GtsRenderStage::~GtsRenderStage() = default;

GtsRenderStage::GtsRenderStage(std::string name, const Execution execution)
    : execution(execution), stageName(std::move(name))
{
}
