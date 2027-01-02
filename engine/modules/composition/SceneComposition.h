#pragma once

#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "ColliderShape.h"
#include "AssetCatalog.h"
#include "Entity.h"
#include "PointLightComponent.h"
#include "TransformComponent.h"
#include "Terrain.h"
#include "water/Water.h"
namespace gts::rendering
{
    class VisualAsset;
}

class ECSWorld;
struct EcsControllerContext;

namespace gts::scene
{
    using ColliderOverride = std::optional<std::vector<physics::ColliderShape>>;

    struct Visual
    {
        std::string modelId;
        glm::vec3   tint{1.0f};
        bool        unlit = false;
        std::string appearance{};

        rendering::VisualAsset prepare(const EcsControllerContext&          context,
                                       const assets::AssetCatalog&          catalog,
                                       std::vector<physics::ColliderShape>* defaults = nullptr) const;
        Entity                 instantiate(const EcsControllerContext& context,
                                           const TransformComponent&   local,
                                           const assets::AssetCatalog& catalog,
                                           const ColliderOverride&     colliders = std::nullopt,
                                           Entity                      parent    = INVALID_ENTITY) const;
    };

    struct Effect
    {
        std::string id;
        float       intensityScale   = 1.0f;
        float       emissionStrength = 1.0f;
        bool        enabled          = true;

        void apply(ECSWorld& world, Entity entity, const assets::AssetCatalog& catalog) const;
    };

    bool validCompositionName(std::string_view name);

    struct Composition;

    struct PrefabReference
    {
        std::string                        id;
        std::shared_ptr<const Composition> definition;
    };

    using NodeSource =
        std::variant<std::monostate, Visual, PointLightComponent, Effect, PrefabReference, Terrain, Water>;

    struct Marker
    {
        std::string                        id;
        std::string                        type;
        std::map<std::string, std::string> values;
        bool                               operator==(const Marker&) const = default;
    };

    struct CompositionNodeComponent
    {
        enum class Kind
        {
            Group,
            Visual,
            Light,
            Effect,
            Prefab,
            Terrain,
            WaterSurface,
            Watercourse,
            Waterfall
        };

        Kind        kind;
        std::string prefabId{};
        std::string markerId{};
    };

    struct Node
    {
        std::string           name;
        TransformComponent    local;
        NodeSource            source;
        std::vector<Node>     children;
        ColliderOverride      colliders;
        std::optional<Marker> marker{};

        void preload(const EcsControllerContext& context, const assets::AssetCatalog& catalog) const;
        void validateColliders(const std::vector<physics::ColliderShape>& shapes) const;
        void setColliders(ECSWorld& world, Entity entity, const assets::AssetCatalog& catalog, ColliderOverride shapes);

        Entity
        instantiate(const EcsControllerContext& context, Entity parent, const assets::AssetCatalog& catalog) const;
    };

    struct SpatialBounds
    {
        const Node&                 node;
        assets::AssetManifestBounds bounds;
        bool                        collider;
    };

    struct ResolvedMarker
    {
        const Node& node;
        glm::mat4   pose;
    };

    Entity findMarker(const ECSWorld& world, Entity placement, std::string_view id);

    struct Composition
    {
        std::string        name = "Untitled";
        TransformComponent placement;
        std::vector<Node>  children;
        std::string        id;

        std::optional<Marker>       marker{};
        std::vector<ResolvedMarker> markers(const glm::mat4& placementMatrix) const;
        std::string                 nextMarkerId(std::string_view type) const;
        void                        renewMarkerIds(Node& duplicate) const;

        std::vector<SpatialBounds>  spatialBounds(const assets::AssetCatalog& catalog,
                                                  const glm::mat4&            placementMatrix,
                                                  bool                        includeColliders = true) const;
        assets::AssetManifestBounds visualBounds(const assets::AssetCatalog& catalog) const;
        void                        rescaleWater(ECSWorld&                   world,
                                                 Entity                      entity,
                                                 const Node*                 node,
                                                 const glm::mat4&            proposedWorld,
                                                 const assets::AssetCatalog& catalog) const;
        bool                        references(std::string_view prefabId) const;
        void                        save(const std::filesystem::path& path) const;
        Entity instantiate(const EcsControllerContext& context, const assets::AssetCatalog& catalog) const;
    };
    class CompositionLibrary
    {
        public:
        explicit CompositionLibrary(std::filesystem::path resources = "resources");
        const assets::AssetCatalog&        catalog() const;
        std::shared_ptr<const Composition> prefab(const std::string& id);
        Node                               placement(const assets::AssetKey& key);
        using References = std::map<assets::AssetKey, std::vector<std::string>>;
        References                         validateProject();
        void                               resolveReferences(Composition& content);
        std::shared_ptr<const Composition> load(const std::filesystem::path& path);

        private:
        std::filesystem::path                                               root;
        assets::AssetCatalog                                                assetsById;
        std::map<std::filesystem::path, std::shared_ptr<const Composition>> documents;
    };
} // namespace gts::scene
