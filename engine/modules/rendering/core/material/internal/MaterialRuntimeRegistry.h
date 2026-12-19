#pragma once

class ECSWorld;

namespace gts::rendering
{
    class MaterialRuntime;
    const MaterialRuntime* findMaterialRuntime(const ECSWorld& world);
    void                   resetMaterialRuntime(ECSWorld& world);
} // namespace gts::rendering
