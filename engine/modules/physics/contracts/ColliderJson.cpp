#include "ColliderJson.h"

#include <stdexcept>
#include <string>
#include <utility>
#include <variant>

namespace gts::physics
{
    std::vector<ColliderShape> readColliders(const GtsJsonValue& owner, const glm::mat4& placement)
    {
        const auto&                entries = owner.requireArray("colliders");
        std::vector<ColliderShape> shapes;
        shapes.reserve(entries.size());
        for (const auto& entry : entries)
        {
            auto& shape = shapes.emplace_back();
            try
            {
                const auto& type = entry.requireString("type");
                if (type == "box")
                {
                    entry.requireOnlyKeys({"type", "role", "position", "rotation", "size"});
                    shape.geometry = Box{entry.requireVec3("size")};
                }
                else if (type == "sphere")
                {
                    entry.requireOnlyKeys({"type", "role", "position", "rotation", "radius"});
                    shape.geometry = Sphere{entry.requireFloat("radius")};
                }
                else if (type == "capsule")
                {
                    entry.requireOnlyKeys({"type", "role", "position", "rotation", "radius", "height"});
                    shape.geometry = Capsule{entry.requireFloat("radius"), entry.requireFloat("height")};
                }
                else if (type == "mesh")
                {
                    entry.requireOnlyKeys({"type", "role", "position", "rotation"});
                    shape.geometry = TriangleMesh{};
                }
                else
                    throw std::invalid_argument("Unknown collider type '" + type + "'");

                if (entry.find("role"))
                {
                    const auto& role = entry.requireString("role");
                    if (role == "trigger")
                        shape.role = ColliderRole::Trigger;
                    else if (role != "solid")
                        throw std::invalid_argument("Unknown collider role '" + role + "'");
                }
                if (entry.find("position"))
                    shape.position = entry.requireVec3("position");
                if (entry.find("rotation"))
                    shape.rotation = entry.requireVec3("rotation");
                shape.validatePlacement(placement);
            }
            catch (const std::invalid_argument& error)
            {
                throw std::invalid_argument("colliders[" + std::to_string(shapes.size() - 1) + "]: " + error.what());
            }
        }
        return shapes;
    }

    GtsJsonValue writeColliders(std::span<const ColliderShape> shapes)
    {
        GtsJsonValue::Array entries;
        entries.reserve(shapes.size());
        for (const auto& shape : shapes)
        {
            shape.validate();
            GtsJsonValue::Object entry;
            if (const auto* box = std::get_if<Box>(&shape.geometry))
                entry = {{"type", "box"}, {"size", box->size}};
            else if (const auto* sphere = std::get_if<Sphere>(&shape.geometry))
                entry = {{"type", "sphere"}, {"radius", sphere->radius}};
            else if (std::holds_alternative<TriangleMesh>(shape.geometry))
                entry = {{"type", "mesh"}};
            else
            {
                const auto& capsule = std::get<Capsule>(shape.geometry);
                entry               = {{"type", "capsule"}, {"radius", capsule.radius}, {"height", capsule.height}};
            }
            entry.emplace_back("role", shape.role == ColliderRole::Trigger ? "trigger" : "solid");
            entry.emplace_back("position", shape.position);
            entry.emplace_back("rotation", shape.rotation);
            entries.emplace_back(std::move(entry));
        }
        return entries;
    }
} // namespace gts::physics
