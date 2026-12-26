#include "ColliderContact.h"

#include <algorithm>

#include "ResolvedColliderShape.h"

namespace gts::physics
{
    double ColliderContact::penetrationDepth() const
    {
        return std::max(0.0, -separation);
    }

    ColliderContact queryColliderContact(const ColliderShape& a,
                                         const glm::mat4&     worldA,
                                         const ColliderShape& b,
                                         const glm::mat4&     worldB)
    {
        const ResolvedColliderShape first(a, worldA);
        const ResolvedColliderShape second(b, worldB);
        ColliderContact             contact;
        // Keep the points on the true surfaces when float roundoff closes a small gap.
        if (first.overlaps(second, &contact))
            contact.separation = std::min(0.0, contact.separation);
        return contact;
    }
} // namespace gts::physics
