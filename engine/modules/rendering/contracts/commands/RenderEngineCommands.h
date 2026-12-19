#pragma once

class GtsCommandBuffer;

namespace gts::rendering
{
    void requestSetFrustumCullingEnabled(GtsCommandBuffer& commands, bool enabled);
    void requestSetFrustumFreeze(GtsCommandBuffer& commands, bool frozen);
} // namespace gts::rendering
