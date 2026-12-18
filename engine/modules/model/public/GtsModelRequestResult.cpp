#include "GtsModelRequestResult.h"

#include <utility>

bool GtsModelRequestResult::succeeded() const
{
    return static_cast<bool>(resource);
}

const GtsModelHandle& GtsModelRequestResult::handle() const
{
    return resource;
}

const std::vector<GtsModelDiagnostic>& GtsModelRequestResult::diagnostics() const
{
    return messages;
}

GtsModelRequestResult::GtsModelRequestResult(GtsModelHandle resource, std::vector<GtsModelDiagnostic> diagnostics)
    : resource(std::move(resource)), messages(std::move(diagnostics))
{
}
