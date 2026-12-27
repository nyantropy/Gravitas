#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "ClothBinding.h"
#include "GtsModelHandle.h"
#include "GlmConfig.h"

class ECSWorld;
class GtsModelInstance;
struct GtsModelCloth;

namespace gts::physics
{
    struct ClothDistance
    {
        uint32_t first;
        uint32_t second;
        float    length;
    };

    struct ClothPattern;
    struct GarmentPattern;

    std::shared_ptr<const ClothPattern> prepareCloth(const GtsModelHandle&                 model,
                                                     std::span<const assets::ClothBinding> bindings);

    struct ClothGarment
    {
        assets::ClothSettings      settings;
        bool                       reset            = false;
        float                      stepMilliseconds = 0;
        std::span<const glm::vec3> positions() const;

        private:
        friend class ClothComponent;
        void                   step(const GarmentPattern& garment,
                                    const GtsModelCloth&  surface,
                                    const glm::vec3&      gravity,
                                    const glm::vec3&      up);
        double                 remainder = 0;
        std::vector<glm::vec3> targets;
        std::vector<glm::vec3> points;
        std::vector<glm::vec3> previous;
        std::vector<glm::vec3> velocity;
        std::vector<glm::vec3> anchorLambda;
        std::vector<glm::vec3> centers;
        std::vector<float>     distanceLambda;
    };

    class ClothComponent
    {
        public:
        explicit ClothComponent(std::shared_ptr<const ClothPattern> pattern);
        std::span<ClothGarment>        garments();
        std::span<const ClothGarment>  garments() const;
        std::span<const ClothDistance> edges(uint32_t garment) const;
        void                           advance(GtsModelInstance& instance, const glm::mat4& placement, double seconds);

        private:
        std::shared_ptr<const ClothPattern> pattern;
        std::vector<ClothGarment>           states;
    };

    void advanceCloth(ECSWorld& world, double seconds);
} // namespace gts::physics
