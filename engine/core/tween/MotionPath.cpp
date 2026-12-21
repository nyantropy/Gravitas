#include "MotionPath.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <stdexcept>

#include <gtx/spline.hpp>

namespace gts::tween
{
    glm::dvec3 MotionPath::Segment::positionAt(double t) const
    {
        if (mode == Interpolation::Linear)
            return glm::mix(start, end, t);
        return glm::hermite(start, startTangent, end, endTangent, t);
    }

    MotionPath::MotionPath(std::span<const Point> points)
    {
        if (points.size() < 2)
            throw std::invalid_argument("A motion path needs at least two points");

        segments.reserve(points.size() - 1);
        for (size_t i = 1; i < points.size(); ++i)
        {
            const glm::dvec3 start    = points[i - 1].position;
            const glm::dvec3 end      = points[i].position;
            const double     distance = glm::distance(start, end);
            if (!std::isfinite(distance) || distance == 0.0)
                throw std::invalid_argument("Motion path points must be finite and consecutive points must differ");

            const glm::dvec3 direction = (end - start) / distance;
            const auto       mode      = points[i - 1].outgoing;
            if (mode != Interpolation::Linear && mode != Interpolation::Smooth)
                throw std::invalid_argument("Unknown motion path interpolation mode");
            segments.push_back({mode, start, end, direction, direction, {}});
        }

        // Join smooth segments using unit directions so a long chord cannot pull a short one off course.
        for (size_t i = 1; i < segments.size(); ++i)
        {
            auto&      previous  = segments[i - 1];
            auto&      next      = segments[i];
            const bool smoothIn  = previous.mode == Interpolation::Smooth;
            const bool smoothOut = next.mode == Interpolation::Smooth;
            if (smoothIn && smoothOut)
            {
                const auto tangent  = (previous.endTangent + next.startTangent) * 0.5;
                previous.endTangent = tangent;
                next.startTangent   = tangent;
            }
            else if (smoothIn)
                previous.endTangent = next.startTangent;
            else if (smoothOut)
                next.startTangent = previous.endTangent;
        }

        double total = 0.0;
        for (auto& segment : segments)
        {
            const double chord = glm::distance(segment.start, segment.end);
            segment.startTangent *= chord;
            segment.endTangent *= chord;

            // Bake cumulative arc lengths once. Straight segments need only their endpoints.
            constexpr size_t CURVE_STEPS = 64;
            const size_t     steps       = segment.mode == Interpolation::Linear ? 1 : CURVE_STEPS;
            segment.distances.resize(steps + 1);
            segment.distances.front() = total;
            auto previous             = segment.start;
            for (size_t step = 1; step <= steps; ++step)
            {
                const auto   position = segment.positionAt(static_cast<double>(step) / steps);
                const double distance = glm::distance(previous, position);
                if (!(total + distance > total))
                    throw std::invalid_argument("Motion path segment is too small to resolve");
                total += distance;
                segment.distances[step] = total;
                previous                = position;
            }
        }
    }

    double MotionPath::length() const
    {
        return segments.back().distances.back();
    }

    MotionPath::Sample MotionPath::sample(double progress) const
    {
        if (!std::isfinite(progress))
            throw std::invalid_argument("Motion path progress must be finite");

        const double distance = std::clamp(progress, 0.0, 1.0) * length();
        // Use the outgoing segment at a join. The final segment includes the endpoint.
        const auto beforeEnd = [](double target, const Segment& part)
        {
            return target < part.distances.back();
        };
        const auto   segment   = std::upper_bound(segments.begin(), segments.end() - 1, distance, beforeEnd);
        const auto&  distances = segment->distances;
        const auto   right     = std::upper_bound(distances.begin() + 1, distances.end() - 1, distance);
        const auto   left      = right - 1;
        const double fraction  = (distance - *left) / (*right - *left);
        const double t         = (static_cast<double>(left - distances.begin()) + fraction) / (distances.size() - 1);

        const auto chord    = segment->end - segment->start;
        const auto tangent  = (6.0 * t * (1.0 - t)) * chord + ((3.0 * t - 4.0) * t + 1.0) * segment->startTangent +
                              ((3.0 * t - 2.0) * t) * segment->endTangent;
        const auto position = segment->positionAt(t);
        if (glm::any(glm::greaterThan(glm::abs(position), glm::dvec3(std::numeric_limits<float>::max()))))
            throw std::overflow_error("Motion path position exceeds the range of a vec3");
        // A reversal can have zero derivative at the knot.
        return {position, glm::normalize(glm::dot(tangent, tangent) > 0.0 ? tangent : chord)};
    }
} // namespace gts::tween
