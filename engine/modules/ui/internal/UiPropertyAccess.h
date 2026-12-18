#pragma once

#include "UiAnimationTypes.h"

class UiDocument;

namespace gts::ui::detail
{
    bool setUiAnimationProperty(UiDocument&             document,
                                UiHandle                target,
                                UiAnimationProperty     property,
                                const UiAnimationValue& value);
}
