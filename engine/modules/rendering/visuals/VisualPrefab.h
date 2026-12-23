#pragma once

#include <filesystem>
#include <string>
#include <variant>
#include <vector>

#include "Entity.h"
#include "PointLightComponent.h"
#include "TransformComponent.h"
#include "VisualAsset.h"

struct EcsControllerContext;

namespace gts::rendering
{
    struct VisualPrefabEffect
    {
        std::string path;
        float       intensityScale   = 1.0f;
        float       emissionStrength = 1.0f;
        bool        enabled          = true;
    };

    struct VisualPrefabAttachment
    {
        std::string                                           name;
        TransformComponent                                    local;
        std::variant<PointLightComponent, VisualPrefabEffect> source;

        Entity instantiate(ECSWorld& world, Entity parent, const std::filesystem::path& assetsRoot) const;
        void   applySource(ECSWorld& world, Entity entity, const std::filesystem::path& assetsRoot) const;
    };

    struct VisualPrefabPart
    {
        std::string        name;
        std::string        manifest;
        TransformComponent local;
        glm::vec3                           tint{1.0f};
        bool                                unlit = false;
        std::vector<VisualPrefabAttachment> attachments;

        VisualAsset prepare(const EcsControllerContext& context, const std::filesystem::path& assetsRoot) const;
        Entity
        instantiate(const EcsControllerContext& context, Entity parent, const std::filesystem::path& assetsRoot) const;
    };

    struct VisualPrefab
    {
        TransformComponent            placement;
        std::vector<VisualPrefabPart> parts;

        static VisualPrefab load(const std::filesystem::path& path);
        void                save(const std::filesystem::path& path) const;
        Entity instantiate(const EcsControllerContext& context, const std::filesystem::path& assetsRoot) const;
    };
} // namespace gts::rendering
