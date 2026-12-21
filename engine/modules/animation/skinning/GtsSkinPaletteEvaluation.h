#pragma once

#include <optional>
#include <string>
#include <vector>

#include "GtsSkinPalette.h"

struct GtsAnimationPose;
struct GtsSkinBinding;
struct GtsAnimationHierarchy;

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
    evaluateGtsSkinPalette(const GtsAnimationPose&, const GtsSkinBinding&, const GtsAnimationHierarchy&);
    GtsSkinPaletteEvaluationResult(std::optional<GtsSkinPalette>              palette,
                                   std::vector<GtsSkinPaletteEvaluationError> diagnostics);
    std::optional<GtsSkinPalette>              evaluatedPalette;
    std::vector<GtsSkinPaletteEvaluationError> errors;
};

[[nodiscard]] GtsSkinPaletteEvaluationResult evaluateGtsSkinPalette(const GtsAnimationPose&      pose,
                                                                    const GtsSkinBinding&        binding,
                                                                    const GtsAnimationHierarchy& hierarchy);
