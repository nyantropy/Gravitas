#pragma once

#include <cstddef>
#include <unordered_map>
#include "MaterialReferenceHelpers.h"

namespace gts::rendering
{
    struct UnlitMaterialDescriptorHash
    {
        std::size_t operator()(const UnlitMaterialDescriptor& descriptor) const noexcept;

        private:
        static void combine(std::size_t& seed, std::size_t value) noexcept;
    };

    using SharedUnlitMaterialCache =
        std::unordered_map<UnlitMaterialDescriptor, MaterialInstanceHandle, UnlitMaterialDescriptorHash>;

    SharedUnlitMaterialCache& sharedUnlitMaterialCache(ECSWorld& world);
    void                      resetSharedUnlitMaterialCache(ECSWorld& world);
} // namespace gts::rendering
