#include "ModelThumbnail.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <span>
#include <variant>
#include "GtsImageDecode.h"
#include <vector>
#include "GtsModelAsset.h"
#include <gtc/matrix_transform.hpp>

namespace gts::rendering
{
    TextureCookInput
    modelThumbnail(const GtsModelAsset& model, std::optional<uint32_t> collisionMesh, AssetBounds& bounds)
    {
        // Fit all visual instances into a common orthographic view of the authored pose.
        struct Part
        {
            const GtsModelPrimitive& primitive;
            std::vector<glm::vec3>   points;
        };
        std::vector<Part> parts;
        glm::vec3         low(std::numeric_limits<float>::max());
        glm::vec3         high(-low);
        const auto        camera  = glm::lookAtRH(glm::vec3(1, .72f, 1.65f), glm::vec3(0), glm::vec3(0, 1, 0));
        const auto        project = [&](const auto& self, uint32_t index, const glm::mat4& parent) -> void
        {
            const auto& node = model.nodes[index];
            const auto  pose = parent * node.localTransform;
            for (const auto child : node.children)
                self(self, child, pose);
            if (!node.meshIndex || node.meshIndex == collisionMesh)
                return;
            for (const auto& primitive : model.meshes[*node.meshIndex].primitives)
            {
                if (primitive.topology != GtsModelPrimitiveTopology::Triangles)
                    continue;
                auto& part = parts.emplace_back(primitive, std::vector<glm::vec3>{});
                for (const auto vertex : primitive.positions())
                {
                    const auto      world = pose * glm::vec4(vertex, 1);
                    const glm::vec3 position(world);
                    bounds.min   = bounds.valid ? glm::min(bounds.min, position) : position;
                    bounds.max   = bounds.valid ? glm::max(bounds.max, position) : position;
                    bounds.valid = true;
                    const glm::vec3 point(camera * world);
                    low  = glm::min(low, point);
                    high = glm::max(high, point);
                    part.points.push_back(point);
                }
            }
        };
        for (const auto root : model.rootNodes)
            project(project, root, glm::mat4(1));

        constexpr int    size = 160;
        TextureCookInput image;
        image.debugName = "Model thumbnail";
        image.width = image.height = size;
        image.sourceChannelCount   = 4;
        image.rgba8Pixels.resize(size * size * 4);
        std::vector<float>           depth(size * size, std::numeric_limits<float>::lowest());
        const float                  scale = .9f * size / std::max({high.x - low.x, high.y - low.y, .00001f});
        const auto                   light = glm::normalize(glm::vec3(-.4f, -.8f, .55f));
        std::vector<GtsDecodedImage> textures(model.images.size());
        for (auto& [primitive, points] : parts)
        {
            for (auto& p : points)
                p = (p - (low + high) * .5f) * glm::vec3(scale, -scale, scale) + glm::vec3(size * .5f, size * .5f, 0);

            const auto* material = primitive.materialIndex ? &model.materials[*primitive.materialIndex] : nullptr;
            const auto* binding  = material && material->baseColorImage ? &*material->baseColorImage : nullptr;
            std::span<const glm::vec4> colors;
            std::span<const glm::vec2> coordinates;
            for (const auto& attribute : primitive.attributes)
            {
                if (attribute.semantic == GtsVertexSemantic::Color && attribute.setIndex == 0)
                    colors = std::get<std::vector<glm::vec4>>(attribute.values);
                if (binding && attribute.semantic == GtsVertexSemantic::TexCoord &&
                    attribute.setIndex == binding->texCoordSet)
                    coordinates = std::get<std::vector<glm::vec2>>(attribute.values);
            }
            const GtsDecodedImage* texture = nullptr;
            if (binding && !coordinates.empty())
            {
                auto& decoded = textures[binding->imageIndex];
                if (decoded.rgba8Pixels.empty())
                {
                    const auto& source = model.images[binding->imageIndex].source;
                    if (const auto* path = std::get_if<std::filesystem::path>(&source))
                        decodeGtsImage(*path, decoded);
                    else
                        decodeGtsImage(std::get<GtsModelEmbeddedImage>(source).bytes, decoded);
                }
                if (!decoded.rgba8Pixels.empty())
                    texture = &decoded;
            }
            const auto&  indices = primitive.indices;
            const size_t count   = indices.empty() ? points.size() : indices.size();
            const auto   index   = [&](size_t i)
            {
                return indices.empty() ? i : indices[i];
            };
            for (size_t i = 0; i + 2 < count; i += 3)
            {
                const auto ia     = index(i);
                const auto ib     = index(i + 1);
                const auto ic     = index(i + 2);
                const auto a      = points[ia];
                const auto b      = points[ib];
                const auto c      = points[ic];
                const auto normal = glm::cross(b - a, c - a);
                if (std::abs(normal.z) < .00001f)
                    continue;
                const auto  min    = glm::max(glm::ivec2(0), glm::ivec2(glm::min(a, glm::min(b, c))));
                const auto  max    = glm::min(glm::ivec2(size - 1), glm::ivec2(glm::max(a, glm::max(b, c))));
                const auto  facing = glm::normalize(normal) * glm::sign(normal.z);
                const float shade  = .24f + .76f * std::max(0.f, glm::dot(light, facing));
                for (int y = min.y; y <= max.y; ++y)
                    for (int x = min.x; x <= max.x; ++x)
                    {
                        const auto  offset = glm::vec3(x + .5f, y + .5f, 0) - a;
                        const float u      = glm::cross(offset, c - a).z / normal.z;
                        const float v      = glm::cross(b - a, offset).z / normal.z;
                        if (u < 0 || v < 0 || u + v > 1)
                            continue;
                        const float z     = a.z + u * (b.z - a.z) + v * (c.z - a.z);
                        const int   pixel = y * size + x;
                        if (z <= depth[pixel])
                            continue;
                        auto base = material ? material->baseColor : glm::vec4(1);
                        if (!colors.empty())
                            base *= (1 - u - v) * colors[ia] + u * colors[ib] + v * colors[ic];
                        auto rgb = glm::sqrt(glm::clamp(glm::vec3(base) * shade, 0.f, 1.f)) * 255.f;
                        if (texture)
                        {
                            const auto uv =
                                glm::fract((1 - u - v) * coordinates[ia] + u * coordinates[ib] + v * coordinates[ic]);
                            const auto xTex =
                                std::min(texture->width - 1, static_cast<uint32_t>(uv.x * texture->width));
                            const auto yTex =
                                std::min(texture->height - 1, static_cast<uint32_t>(uv.y * texture->height));
                            const auto* sample = texture->rgba8Pixels.data() + 4 * (yTex * texture->width + xTex);
                            rgb *= glm::vec3(sample[0], sample[1], sample[2]) / 255.f;
                            base.a *= sample[3] / 255.f;
                        }
                        if (material && material->alphaMode == GtsModelAlphaMode::Mask &&
                            base.a < material->alphaCutoff)
                            continue;
                        depth[pixel] = z;
                        for (int channel = 0; channel < 3; ++channel)
                            image.rgba8Pixels[pixel * 4 + channel] = static_cast<uint8_t>(rgb[channel]);
                        image.rgba8Pixels[pixel * 4 + 3] = 255;
                    }
            }
        }
        return image;
    }
} // namespace gts::rendering
