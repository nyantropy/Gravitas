#pragma once

#include <optional>
#include <string>
#include <vector>
#include "ViewportEditing.h"
#include "GlmConfig.h"

namespace gts::scene
{
    struct Composition;
    struct Marker;
} // namespace gts::scene

namespace gts::tools
{
    enum class MarkerTarget
    {
        Definition,
        Group,
        Model,
        Prefab
    };

    struct MarkerField
    {
        std::string              key;
        std::string              label;
        std::string              initial;
        std::vector<std::string> choices{};
        std::string              referenceType{};
        int                      minimum = 0;
        int                      maximum = 0;
    };

    struct MarkerType
    {
        std::string               id;
        std::string               label;
        std::vector<MarkerTarget> targets;
        std::vector<MarkerField>  fields{};
        std::string               previewModel{};
        glm::vec3                 previewOffset{};
        std::string (*gridPlane)(const scene::Marker&) = nullptr;
    };

    // Poses and guides are relative to the owning definition. Hosts never receive a preview world.
    struct MarkerGuide
    {
        glm::mat4   pose{1};
        glm::vec3   size{};
        glm::vec3   color{1};
        std::string gridPlane{};
    };

    struct MarkerToolCatalog
    {
        std::vector<MarkerType> types;
        ViewportEditing viewport;
        std::optional<glm::mat4> (*snap)(const scene::Composition&, const scene::Marker&, glm::vec3) = nullptr;
        std::vector<MarkerGuide> (*guides)(const scene::Composition&)                                = nullptr;
        void (*validate)(const scene::Composition&)                                                  = nullptr;
    };
} // namespace gts::tools
