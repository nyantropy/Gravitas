#pragma once

#include <cstddef>
#include <unordered_map>
#include "MaterialReferenceHelpers.h"

namespace gts::rendering
{
    struct SurfaceMaterialDescriptorHash
    {
        std::size_t operator()(const SurfaceMaterialDescriptor& descriptor) const noexcept;

        private:
        static void combine(std::size_t& seed, std::size_t value) noexcept;
    };

    using SharedSurfaceMaterialCache =
        std::unordered_map<SurfaceMaterialDescriptor, MaterialInstanceHandle, SurfaceMaterialDescriptorHash>;

    SharedSurfaceMaterialCache& sharedSurfaceMaterialCache(ECSWorld& world);
} // namespace gts::rendering
