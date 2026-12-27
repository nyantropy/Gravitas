#include "ClothPreparation.h"

#include <algorithm>
#include <limits>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "GtsModelAsset.h"
#include "GtsSkinnedMeshPreparation.h"

namespace gts::rendering
{
    namespace
    {
        uint32_t clothNode(const GtsModelAsset& model, const std::string& name)
        {
            if (std::ranges::count(model.nodes, name, &GtsModelNode::name) != 1)
                throw std::invalid_argument("Expected one cloth node named " + name);
            const auto node = std::ranges::find(model.nodes, name, &GtsModelNode::name);
            if (!node->meshIndex || !node->skinBindingIndex ||
                std::ranges::count(model.nodes, node->meshIndex, &GtsModelNode::meshIndex) != 1)
                throw std::invalid_argument("Cloth needs a dedicated skinned mesh on " + name);
            return static_cast<uint32_t>(node - model.nodes.begin());
        }

        // Retain the offset from the nearest point, including beyond a panel boundary.
        void consider(GtsClothSurfaceBinding& binding,
                      uint32_t                triangle,
                      const glm::vec3&        barycentric,
                      const glm::vec3&        offset)
        {
            if (glm::dot(offset, offset) < glm::dot(binding.offset, binding.offset))
            {
                binding.triangle    = triangle;
                binding.barycentric = barycentric;
                binding.offset      = offset;
            }
        }
    } // namespace

    void prepareCloth(GtsModelAsset& model, std::span<const assets::ClothBinding> bindings)
    {
        for (const auto& source : bindings)
        {
            auto&       simulation   = model.nodes.at(clothNode(model, source.simulationNode));
            const auto  garmentIndex = clothNode(model, source.garmentNode);
            const auto& garment      = model.nodes[garmentIndex];
            if (simulation.skinBindingIndex != garment.skinBindingIndex || &simulation == &garment)
                throw std::invalid_argument("Expected separate cloth meshes sharing a skin on " + garment.name);

            auto& cloth          = model.cloth.emplace_back();
            cloth.garmentNode    = garmentIndex;
            cloth.skinBinding    = *simulation.skinBindingIndex;
            const auto& mesh     = model.meshes.at(*simulation.meshIndex);
            const auto& skin     = model.skinBindings.at(cloth.skinBinding).binding;
            const auto  prepared = prepareGtsSkinnedMesh(mesh, skin);
            if (!prepared.succeeded())
                throw std::invalid_argument(simulation.name + ": " + prepared.diagnostics().front().message);

            // Match by authored point identity. Coincident panels can move independently.
            std::map<uint32_t, uint32_t> particles;
            std::vector<uint32_t>        remap;
            for (const auto& primitive : mesh.primitives)
            {
                if (!primitive.cloth || primitive.cloth->pins.empty())
                    throw std::invalid_argument("Missing simulation IDs or pins on " + simulation.name);
                const auto& attributes = *primitive.cloth;
                for (size_t i = 0; i < attributes.pointIds.size(); ++i)
                {
                    const auto& vertex           = prepared.mesh()->vertices.at(remap.size());
                    const auto [point, inserted] = particles.emplace(attributes.pointIds[i], cloth.particles.size());
                    if (inserted)
                        cloth.particles.push_back({vertex.pos, vertex.joints, vertex.weights, attributes.pins[i]});
                    else
                    {
                        const auto& particle = cloth.particles[point->second];
                        if (particle.position != vertex.pos || particle.joints != vertex.joints ||
                            particle.weights != vertex.weights || particle.pin != attributes.pins[i])
                            throw std::invalid_argument("Inconsistent split cloth point on " + simulation.name);
                    }
                    remap.push_back(point->second);
                }
            }

            const auto& indices = prepared.mesh()->indices;
            for (size_t i = 0; i < indices.size(); i += 3)
                cloth.triangles.emplace_back(remap[indices[i]], remap[indices[i + 1]], remap[indices[i + 2]]);

            auto& visible = model.meshes.at(*garment.meshIndex);
            for (auto& primitive : visible.primitives)
            {
                if (!primitive.cloth || primitive.cloth->influences.empty())
                    throw std::invalid_argument("Missing cloth influences on " + garment.name);
                const auto vertices = primitive.positions();
                if (vertices.size() != primitive.cloth->influences.size())
                    throw std::invalid_argument("Expected one influence per vertex on " + garment.name);
                const auto first = cloth.bindings.size();
                for (const float influence : primitive.cloth->influences)
                    cloth.bindings.push_back({0, {}, glm::vec3(std::numeric_limits<float>::infinity()), influence});

                // Project in the common bind space. Outside a face, test its three segments.
                for (uint32_t t = 0; t < cloth.triangles.size(); ++t)
                {
                    const auto&     tri         = cloth.triangles[t];
                    const glm::vec3 points[]    = {cloth.particles[tri.x].position,
                                                   cloth.particles[tri.y].position,
                                                   cloth.particles[tri.z].position};
                    const auto      ab          = points[1] - points[0];
                    const auto      ac          = points[2] - points[0];
                    const auto      normal      = glm::cross(ab, ac);
                    const float     areaSquared = glm::dot(normal, normal);
                    if (!(areaSquared > 0))
                        throw std::invalid_argument("Degenerate simulation triangle on " + simulation.name);
                    for (size_t i = 0; i < vertices.size(); ++i)
                    {
                        auto&       binding = cloth.bindings.at(first + i);
                        const auto  ap      = vertices[i] - points[0];
                        const float b       = glm::dot(glm::cross(ap, ac), normal) / areaSquared;
                        const float c       = glm::dot(glm::cross(ab, ap), normal) / areaSquared;
                        if (b >= 0 && c >= 0 && b + c <= 1)
                        {
                            consider(binding, t, {1 - (b + c), b, c}, ap - b * ab - c * ac);
                            continue;
                        }
                        for (int j = 0; j < 3; ++j)
                        {
                            const int   k     = (j + 1) % 3;
                            const auto  edge  = points[k] - points[j];
                            const auto  delta = vertices[i] - points[j];
                            const float u     = glm::clamp(glm::dot(delta, edge) / glm::dot(edge, edge), 0.0f, 1.0f);
                            glm::vec3   barycentric(0);
                            barycentric[j] = 1 - u;
                            barycentric[k] = u;
                            consider(binding, t, barycentric, delta - u * edge);
                        }
                    }
                }
                primitive.cloth.reset();
            }

            // Keep hierarchy indices stable. Only the consumed mesh leaves the visual model.
            const uint32_t consumed = *simulation.meshIndex;
            simulation.meshIndex.reset();
            simulation.skinBindingIndex.reset();
            model.meshes.erase(model.meshes.begin() + consumed);
            for (auto& node : model.nodes)
                if (node.meshIndex && *node.meshIndex > consumed)
                    --*node.meshIndex;
        }
    }
} // namespace gts::rendering
