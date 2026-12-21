#pragma once

#include <span>
#include <vector>

#include "GlmConfig.h"

namespace gts::tween
{
    class MotionPath
    {
        public:
        enum class Interpolation
        {
            Linear,
            Smooth
        };

        struct Point
        {
            glm::vec3     position;
            Interpolation outgoing = Interpolation::Smooth;
        };

        struct Sample
        {
            glm::vec3 position;
            glm::vec3 direction;
        };

        explicit MotionPath(std::span<const Point> points);

        double length() const;
        Sample sample(double progress) const;

        private:
        struct Segment
        {
            Interpolation       mode;
            glm::dvec3          start;
            glm::dvec3          end;
            glm::dvec3          startTangent;
            glm::dvec3          endTangent;
            std::vector<double> distances;

            glm::dvec3 positionAt(double t) const;
        };

        std::vector<Segment> segments;
    };
} // namespace gts::tween
