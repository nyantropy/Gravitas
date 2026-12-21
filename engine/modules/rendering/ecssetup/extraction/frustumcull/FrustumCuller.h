#pragma once
#include "GlmConfig.h"
#include <array>

#include "RenderExtractionSnapshot.h"

// Extracts the 6 view-frustum planes from a view-projection matrix and tests
// AABBs against them.  No ECS dependency — takes plain GLM types only.
class FrustumCuller
{
    public:
    // Extract the 6 frustum planes from a combined view-projection matrix.
    // Uses the Gribb-Hartmann method: each plane is a row combination of the
    // matrix.  Planes are NOT normalised — isVisible uses the signed-distance
    // form which does not require unit normals for a correct inside/outside test.
    static FrustumPlanes extractPlanesFromMatrix(const glm::mat4& viewProjection);

    static bool isSphereVisible(const FrustumPlanes& frustum, const glm::vec3& center, float radius);

    // Test a world-space AABB against the frustum.
    // Returns true if the AABB is fully or partially inside the frustum.
    // Returns false only if the AABB is fully outside at least one plane.
    //
    // The positive-vertex test is used: for each plane, find the corner of
    // the AABB that is furthest in the direction of the plane normal (the
    // "positive vertex").  If that corner is on the outside half-space of
    // any plane, the entire AABB is outside the frustum.
    //
    // This is conservative: AABBs that straddle a frustum edge are treated
    // as visible.  This is always correct — it never culls something that
    // should be visible.
    static bool isVisible(const FrustumPlanes& frustum, const glm::vec3& worldMin, const glm::vec3& worldMax);
};
