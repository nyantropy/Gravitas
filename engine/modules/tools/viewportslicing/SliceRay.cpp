#include "SliceRay.h"
#include "clipping/HeightClip.h"
#include <algorithm>
#include <cmath>
#include <limits>
namespace gts::tools
{
    bool insideSlice(const ECSWorld& world, float height)
    {
        const auto limits = rendering::activeHeightClip(world);
        return height >= limits.x && height <= limits.y;
    }
    std::optional<glm::vec2> visibleDistances(const ECSWorld& world, const EngineToolPickRay& ray)
    {
        const auto limits = rendering::activeHeightClip(world);
        if (std::abs(ray.direction.y) < 1.e-8f)
        {
            if (!insideSlice(world, ray.origin.y))
                return std::nullopt;
            return glm::vec2(0, std::numeric_limits<float>::max());
        }
        const auto  t     = (limits - ray.origin.y) / ray.direction.y;
        const float start = std::max(0.f, std::min(t.x, t.y));
        const float end   = std::max(t.x, t.y);
        if (end <= start)
            return std::nullopt;
        return glm::vec2(start, end);
    }
} // namespace gts::tools
