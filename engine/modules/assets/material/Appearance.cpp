#include "Appearance.h"

#include <algorithm>
#include <stdexcept>

namespace gts::assets
{
    void validateAppearances(std::span<const AppearancePart> parts, const AssetAppearances& appearances)
    {
        resolveAppearance(parts, appearances);
        for (const auto& variant : appearances.variants)
        {
            try
            {
                resolveAppearance(parts, appearances, variant.name);
            }
            catch (const std::invalid_argument& error)
            {
                throw std::invalid_argument("Appearance '" + variant.name + "': " + error.what());
            }
        }
    }

    std::vector<PartStyle> resolveAppearance(std::span<const AppearancePart>    parts,
                                             const AssetAppearances&            appearances,
                                             const std::string&                 variant,
                                             std::optional<MaterialColorSource> preview)
    {
        std::vector<PartStyle> styles(parts.size());
        const auto             apply = [&](const Appearance& appearance)
        {
            if (appearance.colorSource)
                for (auto& style : styles)
                    style.source = *appearance.colorSource;
            for (const auto& color : appearance.materials)
            {
                const AppearancePart* match = nullptr;
                for (size_t i = 0; i < parts.size(); ++i)
                    if (parts[i].material == color.material)
                    {
                        if (match && match->materialId != parts[i].materialId)
                            throw std::invalid_argument("Ambiguous material '" + color.material + "'");
                        styles[i].source = color.source;
                        match            = &parts[i];
                    }
                if (!match)
                    throw std::invalid_argument("Unknown material '" + color.material + "'");
            }
            for (const auto& [slot, id] : appearance.assignments)
            {
                const AppearancePart* match = nullptr;
                for (size_t i = 0; i < parts.size(); ++i)
                    if (parts[i].material == slot)
                    {
                        if (match && match->materialId != parts[i].materialId)
                            throw std::invalid_argument("Ambiguous material '" + slot + "'");
                        if (!id.empty() && !parts[i].uv0)
                            throw std::invalid_argument(slot + " requires UV0 for a shared material");
                        styles[i].materialId = id;
                        match                = &parts[i];
                    }
                if (!match)
                    throw std::invalid_argument("Unknown material '" + slot + "'");
            }
            for (const auto& part : appearance.parts)
            {
                const AppearancePart* match = nullptr;
                for (size_t i = 0; i < parts.size(); ++i)
                    if (parts[i].node == part.node && parts[i].material == part.material)
                    {
                        if (match && (match->nodeId != parts[i].nodeId || match->materialId != parts[i].materialId))
                            throw std::invalid_argument("Ambiguous part '" + part.node + "' / '" + part.material + "'");
                        styles[i].visible = part.visible;
                        match             = &parts[i];
                    }
                if (!match)
                    throw std::invalid_argument("Unknown part '" + part.node + "' / '" + part.material + "'");
            }
        };
        apply(appearances.defaults);
        if (!variant.empty())
        {
            const auto selected = std::ranges::find(appearances.variants, variant, &Appearance::name);
            if (selected == appearances.variants.end())
                throw std::invalid_argument("Unknown appearance '" + variant + "'");
            apply(*selected);
        }
        for (size_t i = 0; i < parts.size(); ++i)
        {
            const auto& part = parts[i];
            if (styles[i].source == MaterialColorSource::VertexColor && !part.vertexColor)
                throw std::invalid_argument(part.node + " / " + part.material + " requires COLOR_0");
            if (styles[i].source == MaterialColorSource::Texture &&
                ((!part.texture && styles[i].materialId.empty()) || !part.uv0))
                throw std::invalid_argument(part.node + " / " + part.material +
                                            " requires a base color texture and UV0");
        }
        if (preview)
            for (auto& style : styles)
                style.source = *preview;
        return styles;
    }
} // namespace gts::assets
