#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>

struct MaterialInstanceHandle
{
    uint32_t id         = 0;
    uint32_t generation = 0;

    bool valid() const;
};

bool operator==(MaterialInstanceHandle lhs, MaterialInstanceHandle rhs);

bool operator!=(MaterialInstanceHandle lhs, MaterialInstanceHandle rhs);

namespace std
{
    template <> struct hash<MaterialInstanceHandle>
    {
        size_t operator()(MaterialInstanceHandle handle) const noexcept;
    };

} // namespace std
