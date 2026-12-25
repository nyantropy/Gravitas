#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>
#include "GtsModelDiagnostic.h"
class GtsModelResource;
// non-owning, scoped to a resource retained by the registry or a model handle
class GtsModelClipReference
{
    public:
    uint32_t                index() const;
    float                   durationSeconds() const;
    const GtsModelResource* model() const;
    bool                    operator==(const GtsModelClipReference&) const = default;

    private:
    friend class GtsModelResource;
    GtsModelClipReference(const GtsModelResource* owner, uint32_t index, float durationSeconds);
    const GtsModelResource* owner;
    uint32_t                clipIndex;
    float                   duration;
};

struct GtsModelClipInfo
{
    GtsModelClipReference reference;
    std::string           name;
    std::vector<uint32_t> compatibleUses;
};

struct GtsModelClipLookupResult
{
    std::optional<GtsModelClipReference> reference;
    std::vector<GtsModelDiagnostic>      diagnostics;
    bool                                 succeeded() const;
};
