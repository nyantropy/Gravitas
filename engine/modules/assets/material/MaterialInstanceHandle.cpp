#include "MaterialInstanceHandle.h"

bool MaterialInstanceHandle::valid() const
{
    return id != 0;
}

bool operator==(MaterialInstanceHandle lhs, MaterialInstanceHandle rhs)
{
    return lhs.id == rhs.id && lhs.generation == rhs.generation;
}

bool operator!=(MaterialInstanceHandle lhs, MaterialInstanceHandle rhs)
{
    return !(lhs == rhs);
}

size_t std::hash<MaterialInstanceHandle>::operator()(MaterialInstanceHandle handle) const noexcept
{
    return (static_cast<size_t>(handle.id) << 32u) ^ static_cast<size_t>(handle.generation);
}
