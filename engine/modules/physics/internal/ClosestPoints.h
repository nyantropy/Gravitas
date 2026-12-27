#pragma once

#include <limits>

#include "GlmConfig.h"

namespace gts::physics
{
    struct OrientedBox;

    // World transforms are floats. Allow half a float epsilon on projected extents
    // so roundoff at tangency is treated consistently in both phases.
    inline constexpr double ContactScale = 1.0 + 0.5 * std::numeric_limits<float>::epsilon();

    // Only collapse directions indistinguishable from zero in the double-precision geometry.
    inline constexpr double DirectionTolerance = 8.0 * std::numeric_limits<double>::epsilon();

    struct ClosestPoints
    {
        glm::dvec3 a{0.0};
        glm::dvec3 b{0.0};
        double     distance2 = std::numeric_limits<double>::infinity();
    };

    ClosestPoints closestSegmentBox(const glm::dvec3& origin, const glm::dvec3& direction, const glm::dvec3& extent);
    // Parameters on segments centred at zero and delta with half-axes u and v, in [-1, 1].
    glm::dvec2    closestSegmentParameters(const glm::dvec3& delta, const glm::dvec3& u, const glm::dvec3& v);
    ClosestPoints closestSegments(const glm::dvec3& delta, const glm::dvec3& u, const glm::dvec3& v);
    bool          independentAxes(double crossLength2, double lengthA2, double lengthB2);
    glm::dvec3    projectedHalfBounds(const glm::dmat3& axes, const glm::dvec3& extent);
    double        projectedRadius(const OrientedBox& shape, const glm::dvec3& axis);
} // namespace gts::physics
