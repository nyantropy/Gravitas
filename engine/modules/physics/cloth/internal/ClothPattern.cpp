#include "ClothPattern.h"

#include <algorithm>
#include <map>
#include <numeric>
#include <stdexcept>
#include <string>
#include <utility>

#include "ClothComponent.h"
#include "GtsAnimationHierarchy.h"
#include "GtsModels.h"

namespace gts::physics
{
    std::shared_ptr<const ClothPattern> prepareCloth(const GtsModelHandle&                 model,
                                                     std::span<const assets::ClothBinding> bindings)
    {
        const auto surfaces = listGtsModelCloth(model);
        if (!model || surfaces.size() != bindings.size())
            throw std::invalid_argument("Cloth declarations changed. Recook the model.");

        auto pattern   = std::make_shared<ClothPattern>();
        pattern->model = model;
        pattern->solveOrder.resize(surfaces.size());
        std::iota(pattern->solveOrder.begin(), pattern->solveOrder.end(), 0u);
        std::ranges::stable_sort(pattern->solveOrder,
                                 {},
                                 [&](uint32_t index)
                                 {
                                     return bindings[index].layer;
                                 });
        for (size_t i = 0; i < surfaces.size(); ++i)
        {
            const auto& view    = surfaces[i];
            const auto& binding = bindings[i];
            if (binding.garmentNode != view.garmentName)
                throw std::invalid_argument("Cloth garment order changed. Recook the model.");
            if (binding.layer < 0)
                throw std::invalid_argument("Cloth layers must be nonnegative");

            const auto&            particles = view.surface.particles;
            std::vector<glm::vec3> positions;
            std::vector<uint32_t>  indices;
            positions.reserve(particles.size());
            indices.reserve(view.surface.triangles.size() * 3);
            for (const auto& particle : particles)
                positions.push_back(particle.position);
            for (const auto& triangle : view.surface.triangles)
                indices.insert(indices.end(), {triangle.x, triangle.y, triangle.z});
            auto& garment          = pattern->garments.emplace_back(TriangleMeshData(std::move(positions), indices));
            garment.settings       = binding.settings;
            garment.hierarchyUse   = view.hierarchyUse;
            const auto contactNode = [&](const std::string& bone)
            {
                const auto& nodes = view.hierarchy.nodes;
                if (std::ranges::count(nodes, bone, &GtsAnimationNode::name) != 1)
                    throw std::invalid_argument("Expected one cloth contact bone named " + bone);
                const auto node = std::ranges::find(nodes, bone, &GtsAnimationNode::name);
                return static_cast<uint32_t>(node - nodes.begin());
            };
            for (const auto& sphere : binding.spheres)
                garment.contacts.push_back({contactNode(sphere.bone), sphere.center, sphere.center, sphere.radius});
            for (const auto& capsule : binding.capsules)
                garment.contacts.push_back({contactNode(capsule.bone), capsule.start, capsule.end, capsule.radius});

            garment.innerCount = std::ranges::count_if(bindings,
                                                       [&](const auto& other)
                                                       {
                                                           return other.layer < binding.layer;
                                                       });
            garment.innerSurface = binding.layer < bindings[pattern->solveOrder.back()].layer;

            const auto distance = [&](uint32_t a, uint32_t b)
            {
                return ClothDistance{a, b, glm::distance(particles[a].position, particles[b].position)};
            };
            // One stretch constraint per edge. A pair of adjacent triangles also resists
            // folding through the rest distance between its two opposite vertices.
            struct Edge
            {
                uint32_t opposite;
                size_t   stretch;
            };
            std::map<std::pair<uint32_t, uint32_t>, Edge> edges;
            for (const auto& triangle : view.surface.triangles)
                for (int j = 0; j < 3; ++j)
                {
                    const auto a             = triangle[j];
                    const auto b             = triangle[(j + 1) % 3];
                    const auto c             = triangle[(j + 2) % 3];
                    const auto [edge, first] = edges.try_emplace(std::minmax(a, b), c, garment.stretch.size());
                    if (first)
                        garment.stretch.push_back(distance(a, b));
                    else
                        garment.bend.push_back(distance(edge->second.opposite, c));
                }

            // The tree partitions triangles independently of the cooked constraint order.
            std::vector<bool> assigned(particles.size());
            for (const auto& face : garment.mesh.triangles)
            {
                auto& features = garment.features.emplace_back();
                for (int j = 0; j < 3; ++j)
                {
                    const auto a          = face[j];
                    const auto b          = face[(j + 1) % 3];
                    if (!assigned[a])
                    {
                        features.particles[features.particleCount++] = a;
                        assigned[a]                                  = true;
                    }
                    if (auto edge = edges.extract(std::minmax(a, b)))
                        features.edges[features.edgeCount++] = edge.mapped().stretch;
                }
            }
        }
        return pattern;
    }
} // namespace gts::physics
