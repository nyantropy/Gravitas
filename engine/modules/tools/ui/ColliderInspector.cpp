#include "ColliderInspector.h"

#include <algorithm>
#include <array>
#include <cmath>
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
        using Field = ColliderNumber::Field;
    } // namespace

    ToolPropertySection ColliderInspector::describe(std::span<const physics::ColliderShape> shapes,
                                                    uint32_t                                selection,
                                                    ToolCommand                             select,
                                                    ColliderSource                          source,
                                                    const std::string&                      collisionNode,
                                                    debugdraw::ColliderFilter               filter)
    {
        ToolPropertySection section;
        section.title       = "Colliders";
        section.collapseKey = "colliders";
        section.labelWidth  = filter.solids ? 0.30f : 0.34f;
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

        const auto shapeOptions = [&](ToolPropertyDescriptor& field, bool addShape)
        {
            field.command.collider =
                ColliderGeometry{addShape,
                                 field.uintValue,
                                 filter.solids ? physics::ColliderRole::Solid : physics::ColliderRole::Trigger};
            for (const auto& choice : choices)
                if (!std::holds_alternative<physics::TriangleMesh>(choice.geometry) || !collisionNode.empty())
                    field.enumValues.push_back({static_cast<uint32_t>(choice.geometry.index() + 1), choice.name});
        };

        if (source == ColliderSource::Inherit || source == ColliderSource::Override ||
            source == ColliderSource::Disabled)
        {
            auto& mode            = dropdown("collider.source", "Source", static_cast<uint32_t>(source));
            mode.command.type     = ToolCommandType::SetColliderSource;
            mode.command.collider = source;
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
            for (size_t i = 0; i < shapes.size(); ++i)
            {
                const auto& shape = shapes[i];
                if (!filter.shows(shape))
                    continue;
                const auto number = static_cast<uint32_t>(i + 1);
                const auto type   = choices.at(shape.geometry.index()).name;
                const auto role   = shape.role == physics::ColliderRole::Trigger ? "Trigger" : "Solid";
                selector.enumValues.push_back({number, std::to_string(number) + "  " + type + " / " + role});
            }
            if (selector.enumValues.size() == 1)
                selector.enumValues.front().label = "None visible";
        }
        if (source == ColliderSource::ReadOnly)
            return section;

        auto& add = dropdown("collider.add", filter.solids ? "Add" : "Add trigger", 0);
        add.enumValues.push_back({0, "Choose shape..."});
        shapeOptions(add, true);
        if (!selection)
            return section;

        const auto& shape = shapes[selection - 1];

        auto& actions = dropdown("collider.action", "Edit", 0).enumValues;
        actions.push_back({0, "Choose action..."});
        if (source != ColliderSource::Volume && !std::holds_alternative<physics::TriangleMesh>(shape.geometry))
            actions.push_back({static_cast<uint32_t>(ColliderAction::Fit), "Fit to bounds"});
        actions.push_back({static_cast<uint32_t>(ColliderAction::Duplicate), "Duplicate"});
        actions.push_back({static_cast<uint32_t>(ColliderAction::Remove), "Remove"});
        shapeOptions(dropdown("collider.type", "Type", static_cast<uint32_t>(shape.geometry.index() + 1)), false);
        auto& role            = dropdown("collider.role", "Role", static_cast<uint32_t>(shape.role));
        role.command.collider = shape.role;
        role.enumValues       = {{static_cast<uint32_t>(physics::ColliderRole::Solid), "Solid"},
                                 {static_cast<uint32_t>(physics::ColliderRole::Trigger), "Trigger"}};

        const auto number =
            [&](Field fieldType, const std::string& id, const std::string& label, float value, float step, int axis = 0)
        {
            auto field             = floatProperty(id, label, value, -100000, 100000, step);
            field.command          = ToolCommandType::EditCollider;
            field.command.collider = ColliderNumber{fieldType, axis, value};
            fields.push_back(std::move(field));
        };
        const auto vector = [&](Field fieldType, const char* id, const char* label, const glm::vec3& values, float step)
        {
            constexpr std::array axes{"X", "Y", "Z"};
            for (int axis = 0; axis < 3; ++axis)
                number(
                    fieldType, std::string(id) + axes[axis], std::string(label) + axes[axis], values[axis], step, axis);
        };

        if (const auto* box = std::get_if<physics::Box>(&shape.geometry))
            vector(Field::Size, "collider.size", "Size ", box->size, 0.05f);
        else if (const auto* sphere = std::get_if<physics::Sphere>(&shape.geometry))
            number(Field::Radius, "collider.radius", "Radius", sphere->radius, 0.05f);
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
            number(Field::Radius, "collider.radius", "Radius", capsule.radius, 0.05f);
            number(Field::Height, "collider.height", "Height", capsule.height, 0.05f);
        }
        vector(Field::Offset, "collider.position", "Offset ", shape.position, 0.05f);
        vector(Field::RotationDegrees, "collider.rotation", "Deg ", glm::degrees(shape.rotation), 5.0f);
        return section;
    }

    void ColliderInspector::selectOption(ColliderChange& change, uint32_t value)
    {
        if (auto* geometry = std::get_if<ColliderGeometry>(&change))
            geometry->choice = value;
        else if (std::holds_alternative<ColliderSource>(change))
            change = static_cast<ColliderSource>(value);
        else if (std::holds_alternative<physics::ColliderRole>(change))
            change = static_cast<physics::ColliderRole>(value);
        else
            change = static_cast<ColliderAction>(value);
    }

    uint32_t ColliderInspector::edit(std::vector<physics::ColliderShape>& shapes,
                                     uint32_t                             selection,
                                     const ColliderChange&                change,
                                     const assets::AssetManifestBounds*   bounds)
    {
        if (const auto* geometry = std::get_if<ColliderGeometry>(&change))
        {
            const auto& choice = choices.at(geometry->choice - 1);
            if (geometry->add)
            {
                auto& added    = shapes.emplace_back();
                added.geometry = choice.geometry;
                added.role     = geometry->role;
                return static_cast<uint32_t>(shapes.size());
            }
            shapes.at(selection - 1).geometry = choice.geometry;
            return selection;
        }

        auto& shape = shapes.at(selection - 1);
        if (const auto* action = std::get_if<ColliderAction>(&change))
        {
            switch (*action)
            {
            case ColliderAction::Fit:
                if (!bounds)
                    throw std::invalid_argument("Fitting requires visual bounds");
                shape.fitToBounds(bounds->min, bounds->max);
                return selection;
            case ColliderAction::Duplicate:
                shapes.push_back(shape);
                return static_cast<uint32_t>(shapes.size());
            case ColliderAction::Remove:
                shapes.erase(shapes.begin() + (selection - 1));
                return std::min(selection, static_cast<uint32_t>(shapes.size()));
            default:
                throw std::invalid_argument("Unknown collider action");
            }
        }
        if (const auto* role = std::get_if<physics::ColliderRole>(&change))
        {
            if (*role != physics::ColliderRole::Solid && *role != physics::ColliderRole::Trigger)
                throw std::invalid_argument("Unknown collider role");
            shape.role = *role;
            return selection;
        }

        const auto [field, axis, value] = std::get<ColliderNumber>(change);
        if (axis < 0 || axis >= 3 || !std::isfinite(value) || std::abs(value) > 100000)
            throw std::invalid_argument("Invalid collider axis or value");
        switch (field)
        {
        case Field::Offset:
            shape.position[axis] = value;
            break;
        case Field::RotationDegrees:
            shape.rotation[axis] = glm::radians(value);
            break;
        case Field::Size:
            std::get<physics::Box>(shape.geometry).size[axis] = value;
            break;
        case Field::Height:
            std::get<physics::Capsule>(shape.geometry).height = value;
            break;
        case Field::Radius:
            if (auto* sphere = std::get_if<physics::Sphere>(&shape.geometry))
                sphere->radius = value;
            else
                std::get<physics::Capsule>(shape.geometry).radius = value;
            break;
        default:
            throw std::invalid_argument("Unknown collider property");
        }
        return selection;
    }
} // namespace gts::tools
