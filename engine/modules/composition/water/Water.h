#pragma once
#include "AssetCatalog.h"
#include "Entity.h"
#include "GtsStaticVertex.h"
#include "WaterSurface.h"
#include <cstdint>
#include <string>
#include <variant>
#include <vector>

class ECSWorld;

namespace gts::scene
{
    struct WaterAppearance
    {
        std::string    textureId;
        glm::vec4      tint{.01f, .245f, .248f, .85f};
        ::WaterSurface shading{.flowVelocity = {.008f, -.035f},
                               .displacement = .052f,
                               .turbulence   = .34f,
                               .deepColor    = {.004f, .083f, .115f},
                               .absorption   = 1.05f,
                               .refraction   = .021f};
        bool           operator==(const WaterAppearance&) const = default;
    };
    struct WaterRun
    {
        int  z, x, count;
        bool operator==(const WaterRun&) const = default;
    };
    struct PaintedWater
    {
        glm::vec2             origin{-1, -1};
        glm::vec2             spacing{.25f};
        glm::ivec2            size{8, 8};
        std::vector<WaterRun> runs;
        float                 uvScale = .14f;
        bool                  swapUV  = true;
        void                  fill();
        bool                  paint(glm::ivec2 cell, int radius, bool erase);
        bool                  operator==(const PaintedWater&) const = default;
    };
    struct BankPoint
    {
        glm::vec3 position;
        float     width                              = 1;
        bool      operator==(const BankPoint&) const = default;
    };
    struct Watercourse
    {
        std::vector<BankPoint> points{{{0, 0, -1}}, {{0, 0, 1}}};
        bool                   operator==(const Watercourse&) const = default;
    };
    struct Waterfall
    {
        glm::vec3   lip{}, landing{-1, -2, 0};
        glm::vec2   direction{0, 1};
        float       width = 1, landingWidth = 1.27f;
        float       arc = 1, breakup = 1, fan = 1;
        std::string sprayId;
        float       spray                              = 1;
        bool        operator==(const Waterfall&) const = default;
    };
    struct WaterVisualComponent
    {
        Entity owner;
    };
    struct WaterMesh
    {
        std::vector<GtsStaticVertex> vertices;
        std::vector<uint32_t>        indices;
    };
    struct WaterGeometry
    {
        WaterMesh                   surface, fan;
        assets::AssetManifestBounds bounds;
    };
    struct Water
    {
        std::variant<PaintedWater, Watercourse, Waterfall> shape;
        WaterAppearance                                    appearance;
        void                                               validate(const assets::AssetCatalog& catalog) const;
        glm::vec3                                          displacementBounds(glm::vec3 scale) const;
        WaterGeometry                                      geometry(glm::vec3 scale = glm::vec3(1)) const;
        void                                               apply(ECSWorld&                   world,
                                                                 Entity                      entity,
                                                                 const assets::AssetCatalog& catalog,
                                                                 const Water*                previous = nullptr) const;

        private:
        friend struct Composition;
        void realize(ECSWorld&                   world,
                     Entity                      entity,
                     const assets::AssetCatalog& catalog,
                     glm::vec3                   scale,
                     WaterGeometry*              geometryData,
                     const Water*                previous) const;
        void validateAppearance() const;
    };
} // namespace gts::scene
