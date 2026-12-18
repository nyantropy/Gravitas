#pragma once

#include <optional>
#include <string>
#include <vector>

#include "GtsSkinPalette.h"

struct GtsSkeletonPose;
struct GtsSkinBinding;
struct GtsSkeletonAsset;

struct GtsSkinPaletteEvaluationError
{
    std::string code;
    std::string message;
    std::string location;
};

class GtsSkinPaletteEvaluationResult
{
    public:
    bool                                              succeeded() const;
    const GtsSkinPalette*                             palette() const;
    const std::vector<GtsSkinPaletteEvaluationError>& diagnostics() const;

    private:
    friend GtsSkinPaletteEvaluationResult
    evaluateGtsSkinPalette(const GtsSkeletonPose&, const GtsSkinBinding&, const GtsSkeletonAsset&);
    GtsSkinPaletteEvaluationResult(std::optional<GtsSkinPalette>              palette,
                                   std::vector<GtsSkinPaletteEvaluationError> diagnostics);
    std::optional<GtsSkinPalette>              evaluatedPalette;
    std::vector<GtsSkinPaletteEvaluationError> errors;
};

[[nodiscard]] GtsSkinPaletteEvaluationResult
evaluateGtsSkinPalette(const GtsSkeletonPose& pose, const GtsSkinBinding& binding, const GtsSkeletonAsset& skeleton);
