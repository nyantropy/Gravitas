#include "GtsRuntimeModelMaterials.h"
#include "MaterialRuntime.h"
#include <stdexcept>

MaterialInstanceHandle GtsRuntimeModelMaterials::sharedMaterial(const std::string& id) const
{
    if (lifetime.expired())
        throw std::runtime_error("Expired material runtime");
    return runtime->sharedMaterial(id);
}
bool GtsRuntimeModelMaterials::valid() const
{
    if (lifetime.expired())
        return false;
    for (const auto& geometry : bindings)
        for (auto handle : geometry)
            if (!runtime->isInstanceAlive(handle))
                return false;
    return true;
}

MaterialInstanceHandle
GtsRuntimeModelMaterials::materialFor(const GtsRealizedModel& owner, uint32_t geometry, uint32_t primitive) const
{
    if (&owner != model.get() || lifetime.expired() || geometry >= bindings.size() ||
        primitive >= bindings[geometry].size())
        return {};
    const auto handle = bindings[geometry][primitive];
    return runtime->isInstanceAlive(handle) ? handle : MaterialInstanceHandle{};
}

bool GtsRuntimeModelMaterials::isMaterialAlive(MaterialInstanceHandle material) const
{
    return !lifetime.expired() && runtime->isInstanceAlive(material);
}
bool GtsRuntimeModelMaterials::belongsTo(const GtsRealizedModel& owner) const
{
    return model.get() == &owner && valid();
}
std::weak_ptr<const int> GtsRuntimeModelMaterials::scopeToken() const
{
    return lifetime;
}
