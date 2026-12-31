#pragma once

#include <cstdint>
#include <optional>
#include <map>
#include <span>
#include <string>
#include <vector>

namespace gts::assets
{
    enum class MaterialColorSource
    {
        Combined,
        Solid,
        VertexColor,
        Texture
    };

    struct MaterialColor
    {
        std::string         material;
        MaterialColorSource source;

        bool operator==(const MaterialColor&) const = default;
    };

    struct PartVisibility
    {
        std::string node;
        std::string material;
        bool        visible = true;

        bool operator==(const PartVisibility&) const = default;
    };

    struct Appearance
    {
        std::string                        name;
        std::optional<MaterialColorSource> colorSource;
        std::vector<MaterialColor>         materials;
        std::vector<PartVisibility>        parts;
        std::map<std::string, std::string> assignments;

        bool operator==(const Appearance&) const = default;
    };

    struct AssetAppearances
    {
        Appearance              defaults;
        std::vector<Appearance> variants;

        bool operator==(const AssetAppearances&) const = default;
    };

    // One entry per draw range. Flat assets have no node hierarchy.
    struct AppearancePart
    {
        std::string node;
        std::string material;
        bool        vertexColor;
        bool        texture;
        bool        uv0;

        // Local identities distinguish repeated ranges from distinct sources sharing a name.
        uint64_t nodeId     = 0;
        uint64_t materialId = 0;
    };

    struct PartStyle
    {
        MaterialColorSource source  = MaterialColorSource::Combined;
        bool                visible = true;

        std::string materialId;
        bool        operator==(const PartStyle&) const = default;
    };

    void validateAppearances(std::span<const AppearancePart> parts, const AssetAppearances& appearances);
    std::vector<PartStyle> resolveAppearance(std::span<const AppearancePart>    parts,
                                             const AssetAppearances&            appearances,
                                             const std::string&                 variant = {},
                                             std::optional<MaterialColorSource> preview = {});
} // namespace gts::assets
