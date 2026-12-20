#pragma once

class ECSWorld;

namespace gts::rendering
{
    class MaterialRuntime;
    const MaterialRuntime* findMaterialRuntime(const ECSWorld& world);
} // namespace gts::rendering
