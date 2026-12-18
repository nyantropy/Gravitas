#pragma once

#include "GtsRealizedModel.h"
#include "GtsModelDiagnostic.h"

class GtsModelRealizationResult
{
    public:
    bool                                           succeeded() const;
    const std::shared_ptr<const GtsRealizedModel>& model() const;
    const std::vector<GtsModelDiagnostic>&         diagnostics() const;

    private:
    friend GtsModelRealizationResult realizeGtsModel(GtsModelHandle model);
    GtsModelRealizationResult(std::shared_ptr<const GtsRealizedModel> model,
                              std::vector<GtsModelDiagnostic>         diagnostics);
    std::shared_ptr<const GtsRealizedModel> realized;
    std::vector<GtsModelDiagnostic>         messages;
};

// Handles retain validated immutable definitions. No source IO, animation or GPU work.
[[nodiscard]] GtsModelRealizationResult realizeGtsModel(GtsModelHandle model);
