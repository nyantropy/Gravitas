#include "VNExternalPresentationComponent.h"

namespace gts::vn
{
    void VNExternalPresentationComponent::markDirty()
    {
        ++revision;
    }

    void VNExternalPresentationComponent::clear()
    {
        active                 = false;
        background             = VNBackground{};
        dimmingAlpha           = 0.0f;
        suppressSceneRendering = false;
        suppressParticles      = false;
        sprites.clear();
        animationRequests.clear();
        markDirty();
    }
} // namespace gts::vn
