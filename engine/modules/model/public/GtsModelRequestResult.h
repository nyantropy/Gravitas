#pragma once
#include "GtsModelHandle.h"
#include "GtsModelDiagnostic.h"
#include <vector>
class GtsModelRequestResult
{
    public:
    bool                                   succeeded() const;
    const GtsModelHandle&                  handle() const;
    const std::vector<GtsModelDiagnostic>& diagnostics() const;

    private:
    friend class GtsModelRegistry;
    GtsModelRequestResult(GtsModelHandle resource, std::vector<GtsModelDiagnostic> diagnostics);
    GtsModelHandle                  resource;
    std::vector<GtsModelDiagnostic> messages;
};
