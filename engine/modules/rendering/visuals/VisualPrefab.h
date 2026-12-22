#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "Entity.h"
#include "TransformComponent.h"

struct EcsControllerContext;

namespace gts::rendering
{
    struct VisualPrefabPart
    {
        std::string        name;
        std::string        manifest;
        TransformComponent local;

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
