#pragma once

#include <cstdint>
#include <memory>
#include <vector>
#include "GtsRealizedModelMaterials.h"

namespace gts::rendering
{
    class MaterialRuntime;
}

class GtsRuntimeModelMaterials final : public GtsRealizedModelMaterials
{
    public:
    // Associations are scoped by the exact realized model, never by a naked slot from another model.
    MaterialInstanceHandle
    materialFor(const GtsRealizedModel& owner, uint32_t geometry, uint32_t primitive) const override;
    MaterialInstanceHandle   sharedMaterial(const std::string& id) const override;
    bool                     valid() const override;
    bool                     isMaterialAlive(MaterialInstanceHandle material) const override;
    bool                     belongsTo(const GtsRealizedModel& owner) const override;
    std::weak_ptr<const int> scopeToken() const override;

    private:
    friend class GtsModelMaterialRealization;
    std::shared_ptr<const GtsRealizedModel>          model;
    gts::rendering::MaterialRuntime*                 runtime = nullptr;
    std::weak_ptr<const int>                         lifetime;
    std::vector<std::vector<MaterialInstanceHandle>> bindings;
};
