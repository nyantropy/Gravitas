#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "Entity.h"
#include "PointLightComponent.h"
#include "TransformComponent.h"
#include "VisualAsset.h"

class ECSWorld;
struct EcsControllerContext;

namespace gts::scene
{
    struct Visual
    {
        std::string manifest;
        glm::vec3   tint{1.0f};
        bool        unlit = false;

        rendering::VisualAsset prepare(const EcsControllerContext&  context,
                                       const std::filesystem::path& assetsRoot) const;
        Entity                 instantiate(const EcsControllerContext&  context,
                                           const TransformComponent&    local,
                                           const std::filesystem::path& assetsRoot) const;
    };

    struct Effect
    {
        std::string path;
        float       intensityScale   = 1.0f;
        float       emissionStrength = 1.0f;
        bool        enabled          = true;

        void apply(ECSWorld& world, Entity entity, const std::filesystem::path& assetsRoot) const;
    };

    bool validCompositionName(std::string_view name);

    struct PrefabReference
    {
        std::string name;
    };

    using NodeSource = std::variant<std::monostate, Visual, PointLightComponent, Effect, PrefabReference>;

    struct Node
    {
        std::string        name;
        TransformComponent local;
        NodeSource         source;
        std::vector<Node>  children;

        Entity
        instantiate(const EcsControllerContext& context, Entity parent, const std::filesystem::path& assetsRoot) const;
    };

    struct Composition
    {
        TransformComponent placement;
        std::vector<Node>  children;

        static Composition load(const std::filesystem::path& path);
        void               save(const std::filesystem::path& path) const;
        Entity instantiate(const EcsControllerContext& context, const std::filesystem::path& assetsRoot) const;
    };
} // namespace gts::scene
