#include "AssetTypes.h"

#include <algorithm>
#include <utility>

namespace gts::rendering
{
    AssetId stableAssetIdFromLogicalPath(std::string_view logicalPath)
    {
        uint64_t hash = 14695981039346656037ull;
        for (char ch : logicalPath)
        {
            hash ^= static_cast<unsigned char>(ch);
            hash *= 1099511628211ull;
        }
        return hash == InvalidAssetId ? 1ull : hash;
    }

    bool AssetReference::empty() const
    {
        return id == InvalidAssetId && logicalPath.empty();
    }

    AssetReference AssetReference::fromLogicalPath(std::string path)
    {
        AssetReference reference;
        reference.logicalPath = std::move(path);
        reference.id =
            reference.logicalPath.empty() ? InvalidAssetId : stableAssetIdFromLogicalPath(reference.logicalPath);
        return reference;
    }
    bool hasAssetErrors(std::span<const AssetDiagnostic> diagnostics)
    {
        return std::any_of(diagnostics.begin(),
                           diagnostics.end(),
                           [](const AssetDiagnostic& diagnostic)
                           {
                               return diagnostic.severity == AssetDiagnosticSeverity::Error;
                           });
    }
} // namespace gts::rendering
