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

namespace gts
{
    class JobSystem;
}

namespace gts::physics
{
    struct ClothDistance
    {
        uint32_t first;
        uint32_t second;
        float    length;
    };

    struct ClothPattern;
    class ClothLayer;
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
        struct Segment
        {
            glm::vec3 start;
            glm::vec3 end;
        };
        struct Pose
        {
            std::vector<glm::vec3> targets;
            std::vector<Segment>   segments;
        };
        struct Capsule
        {
            glm::vec3 start;
            glm::vec3 axis;
            float     inverseLengthSquared;
            float     radius;
            glm::vec3 minimum;
            glm::vec3 maximum;
        };

        void                    sampleContacts(const GarmentPattern& garment, float fraction);
        void                    projectContacts(glm::vec3&                  point,
                                                const glm::vec3&            up,
                                                float                       floor,
                                                std::span<const ClothLayer> layers,
                                                glm::vec3*                  prior = nullptr) const;
        void                    step(const GarmentPattern&       garment,
                                     const GtsModelCloth&        surface,
                                     const glm::vec3&            gravity,
                                     const glm::vec3&            up,
                                     float                       floor,
                                     std::span<const ClothLayer> layers,
                                     ClothLayer&                 self,
                                     JobSystem*                  jobs);
        bool                    refresh      = false;
        uint64_t                seekRevision = 0;
        uint64_t                cutRevision  = 0;
        Pose                    lastPose;
        Pose                    pose;
        std::vector<Capsule>    capsules;
        Pose                    anchors;
        std::vector<glm::vec3>  points;
        std::vector<glm::vec3>  displayed;
        std::vector<glm::vec3>  previous;
        std::vector<glm::vec3>  freeMotion;
        std::vector<glm::vec3>  velocity;
        std::vector<glm::vec3>  anchorLambda;
        std::vector<float>      distanceLambda;
    };

    class ClothComponent
    {
        public:
        explicit ClothComponent(std::shared_ptr<const ClothPattern> pattern);
        ~ClothComponent();
        ClothComponent(const ClothComponent&);
        ClothComponent(ClothComponent&&) noexcept;
        ClothComponent&                operator=(const ClothComponent&);
        ClothComponent&                operator=(ClothComponent&&) noexcept;
        std::span<ClothGarment>        garments();
        std::span<const ClothGarment>  garments() const;
        std::span<const ClothDistance> edges(uint32_t garment) const;
        void advance(GtsModelInstance& instance, const glm::mat4& placement, double seconds, JobSystem* jobs = nullptr);

        private:
        friend void advanceCloth(ECSWorld& world, double seconds, JobSystem* jobs);
        struct Frame;
        Frame sample(GtsModelInstance& instance, const glm::mat4& placement, double seconds);
        void  solve(const Frame& frame, JobSystem* jobs);
        void  publish(GtsModelInstance& instance, const glm::mat4& placement);

        std::shared_ptr<const ClothPattern> pattern;
        std::vector<ClothGarment>           states;
        std::vector<ClothLayer>             layers;
        double                              remainder = 0;
        glm::mat4                           previousPlacement{1};
    };

    void advanceCloth(ECSWorld& world, double seconds, JobSystem* jobs = nullptr);
} // namespace gts::physics
