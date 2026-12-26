#include "ColliderInspector.h"

#include <algorithm>
#include <array>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>

#include "GlmConfig.h"

namespace gts::tools
{
    namespace
    {
        struct ShapeChoice
        {
            const char*                                name;
            decltype(physics::ColliderShape::geometry) geometry;
        };

        const std::array choices{ShapeChoice{"Box", physics::Box{}},
                                 ShapeChoice{"Sphere", physics::Sphere{}},
                                 ShapeChoice{"Capsule", physics::Capsule{}},
                                 ShapeChoice{"Mesh", physics::TriangleMesh{}}};
        enum Action : uint32_t
        {
            Fit = 1,
            Duplicate,
            Remove
        };
    } // namespace

    ToolPropertySection ColliderInspector::describe(std::span<const physics::ColliderShape> shapes,
                                                    uint32_t                                selection,
                                                    ToolCommand                             select,
                                                    ColliderSource                          source,
                                                    const std::string&                      collisionNode)
    {
        ToolPropertySection section;
        section.title       = "Colliders";
        section.collapseKey = "colliders";
        section.labelWidth  = 0.30f;
        auto& fields        = section.properties;

        const auto dropdown = [&](const char* id, const char* label, uint32_t current) -> ToolPropertyDescriptor&
        {
            auto& field        = fields.emplace_back();
            field.id           = id;
            field.displayName  = label;
            field.kind         = ToolPropertyKind::Enum;
            field.uintValue    = current;
            field.command.type = ToolCommandType::EditCollider;
            return field;
        };

        const auto shapeOptions = [&](ToolPropertyDescriptor& field)
        {
            for (const auto& choice : choices)
                if (!std::holds_alternative<physics::TriangleMesh>(choice.geometry) || !collisionNode.empty())
                    field.enumValues.push_back({static_cast<uint32_t>(choice.geometry.index() + 1), choice.name});
        };

        if (source == ColliderSource::Inherit || source == ColliderSource::Override ||
            source == ColliderSource::Disabled)
        {
            auto& mode        = dropdown("collider.source", "Source", static_cast<uint32_t>(source));
            mode.command.type = ToolCommandType::SetColliderSource;
            mode.enumValues.push_back({static_cast<uint32_t>(ColliderSource::Inherit), "Inherit"});
            if (!shapes.empty())
                mode.enumValues.push_back({static_cast<uint32_t>(ColliderSource::Override), "Override"});
            mode.enumValues.push_back({static_cast<uint32_t>(ColliderSource::Disabled), "Disabled"});
        }

        if (shapes.empty())
            fields.push_back(readOnlyProperty("collider.shapes", "Shapes", "None"));
        else
        {
            auto& selector   = dropdown("collider.shape", "Shape", selection);
            selector.command = std::move(select);
            selector.enumValues.push_back({0, "All shapes"});
            for (const auto& shape : shapes)
            {
                const auto number = static_cast<uint32_t>(selector.enumValues.size());
                const auto type   = choices.at(shape.geometry.index()).name;
                const auto role   = shape.role == physics::ColliderRole::Trigger ? "Trigger" : "Solid";
                selector.enumValues.push_back({number, std::to_string(number) + "  " + type + " / " + role});
            }
        }
        if (source == ColliderSource::ReadOnly)
            return section;

        auto& add = dropdown("collider.add", "Add", 0);
        add.enumValues.push_back({0, "Choose shape..."});
        shapeOptions(add);
        if (!selection)
            return section;

        const auto& shape = shapes[selection - 1];

        auto& actions = dropdown("collider.action", "Edit", 0).enumValues;
        actions.push_back({0, "Choose action..."});
        if (source != ColliderSource::Volume && !std::holds_alternative<physics::TriangleMesh>(shape.geometry))
            actions.push_back({Fit, "Fit to bounds"});
        actions.push_back({Duplicate, "Duplicate"});
        actions.push_back({Remove, "Remove"});
        shapeOptions(dropdown("collider.type", "Type", static_cast<uint32_t>(shape.geometry.index() + 1)));
        dropdown("collider.role", "Role", static_cast<uint32_t>(shape.role)).enumValues = {
            {static_cast<uint32_t>(physics::ColliderRole::Solid), "Solid"},
            {static_cast<uint32_t>(physics::ColliderRole::Trigger), "Trigger"}};

        const auto number = [&](const std::string& id, const std::string& label, float value, float step, int axis = 0)
        {
            auto field          = floatProperty(id, label, value, -100000, 100000, step);
            field.command.type  = ToolCommandType::EditCollider;
            field.command.index = axis;
            fields.push_back(std::move(field));
        };
        const auto vector = [&](const char* id, const char* label, const glm::vec3& values, float step)
        {
            constexpr std::array axes{"X", "Y", "Z"};
            for (int axis = 0; axis < 3; ++axis)
                number(std::string(id) + axes[axis], std::string(label) + axes[axis], values[axis], step, axis);
        };

        if (const auto* box = std::get_if<physics::Box>(&shape.geometry))
            vector("collider.size", "Size ", box->size, 0.05f);
        else if (const auto* sphere = std::get_if<physics::Sphere>(&shape.geometry))
            number("collider.radius", "Radius", sphere->radius, 0.05f);
        else if (const auto* mesh = std::get_if<physics::TriangleMesh>(&shape.geometry))
        {
            fields.push_back(readOnlyProperty("collider.node", "GLB node", collisionNode));
            if (mesh->triangleCount())
                fields.push_back(
                    readOnlyProperty("collider.triangles", "Triangles", std::to_string(mesh->triangleCount())));
        }
        else
        {
            const auto& capsule = std::get<physics::Capsule>(shape.geometry);
            number("collider.radius", "Radius", capsule.radius, 0.05f);
            number("collider.height", "Height", capsule.height, 0.05f);
        }
        vector("collider.position", "Offset ", shape.position, 0.05f);
        vector("collider.rotation", "Deg ", glm::degrees(shape.rotation), 5.0f);
        return section;
    }

    uint32_t ColliderInspector::edit(std::vector<physics::ColliderShape>& shapes,
                                     uint32_t                             selection,
                                     const ToolCommand&                   command,
                                     const assets::AssetManifestBounds*   bounds)
    {
        const auto& field = command.value;
        if (field == "collider.add")
        {
            shapes.emplace_back().geometry = choices.at(command.uintValue - 1).geometry;
            return static_cast<uint32_t>(shapes.size());
        }

        auto& shape = shapes.at(selection - 1);
        if (field == "collider.action")
        {
            switch (command.uintValue)
            {
            case Fit:
                if (!bounds)
                    throw std::invalid_argument("Fitting requires visual bounds");
                shape.fitToBounds(bounds->min, bounds->max);
                break;
            case Duplicate:
                shapes.push_back(shape);
                return static_cast<uint32_t>(shapes.size());
            case Remove:
                shapes.erase(shapes.begin() + (selection - 1));
                return std::min(selection, static_cast<uint32_t>(shapes.size()));
            }
        }
        else if (field == "collider.type")
            shape.geometry = choices.at(command.uintValue - 1).geometry;
        else if (field == "collider.role")
            shape.role = static_cast<physics::ColliderRole>(command.uintValue);
        else if (field.starts_with("collider.position"))
            shape.position[command.index] = command.floatValue;
        else if (field.starts_with("collider.rotation"))
            shape.rotation[command.index] = glm::radians(command.floatValue);
        else if (field.starts_with("collider.size"))
            std::get<physics::Box>(shape.geometry).size[command.index] = command.floatValue;
        else if (field == "collider.height")
            std::get<physics::Capsule>(shape.geometry).height = command.floatValue;
        else if (field == "collider.radius")
        {
            if (auto* sphere = std::get_if<physics::Sphere>(&shape.geometry))
                sphere->radius = command.floatValue;
            else
                std::get<physics::Capsule>(shape.geometry).radius = command.floatValue;
        }
        else
            throw std::invalid_argument("Unknown collider property");
        return selection;
    }
} // namespace gts::tools
