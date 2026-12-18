#include "GtsModelImportResult.h"

#include <algorithm>
#include <iterator>
#include <utility>

#include "GtsModelImportBundleValidation.h"

GtsModelImportResult::GtsModelImportResult(std::optional<GtsModelImportBundle> bundle,
                                           std::vector<GtsModelDiagnostic>     diagnostics)
    : importedAssets(std::move(bundle)), messages(std::move(diagnostics))
{
}

GtsModelImportResult GtsModelImportResult::success(GtsModelAsset asset, std::vector<GtsModelDiagnostic> diagnostics)
{
    return success(GtsModelImportBundle{std::move(asset), {}}, std::move(diagnostics));
}

GtsModelImportResult GtsModelImportResult::success(GtsModelImportBundle            bundle,
                                                   std::vector<GtsModelDiagnostic> diagnostics)
{
    GtsModelImportBundleValidationResult validation = validateGtsModelImportBundle(bundle);
    diagnostics.insert(diagnostics.end(),
                       std::make_move_iterator(validation.diagnostics.begin()),
                       std::make_move_iterator(validation.diagnostics.end()));
    if (hasGtsModelDiagnosticSeverity(diagnostics, GtsModelDiagnosticSeverity::Error))
    {
        return failure(std::move(diagnostics));
    }
    return GtsModelImportResult(std::move(bundle), std::move(diagnostics));
}

GtsModelImportResult GtsModelImportResult::failure(std::vector<GtsModelDiagnostic> diagnostics)
{
    if (!hasGtsModelDiagnosticSeverity(diagnostics, GtsModelDiagnosticSeverity::Error))
    {
        diagnostics.push_back({GtsModelDiagnosticSeverity::Error,
                               "MODEL_IMPORT_FAILED",
                               "Model import failed without an error diagnostic.",
                               {}});
    }
    return GtsModelImportResult(std::nullopt, std::move(diagnostics));
}

bool GtsModelImportResult::hasWarnings() const
{
    return hasGtsModelDiagnosticSeverity(messages, GtsModelDiagnosticSeverity::Warning);
}

bool GtsModelImportResult::succeeded() const
{
    return importedAssets.has_value();
}

const GtsModelImportBundle* GtsModelImportResult::bundle() const
{
    return importedAssets ? &*importedAssets : nullptr;
}

const GtsModelAsset* GtsModelImportResult::asset() const
{
    return importedAssets && importedAssets->model ? &*importedAssets->model : nullptr;
}

const std::vector<GtsModelDiagnostic>& GtsModelImportResult::diagnostics() const
{
    return messages;
}
