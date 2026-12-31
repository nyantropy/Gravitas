#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "ToolCommand.h"
#include <map>
#include "ToolCommandDialog.h"
#include "UiDropdownWidget.h"
#include "UiTypes.h"

namespace gts::tools
{
    enum class ToolPropertyKind
    {
        Label,
        ReadOnlyText,
        Bool,
        Action,
        Float,
        Timeline,
        Int,
        UInt,
        Enum
    };

    enum class TimelinePlayback
    {
        Paused,
        Reverse,
        Forward
    };

    struct ToolColorChannel
    {
        float UiColor::* component;
        UiColor          fill;
    };

    struct ToolPropertyDescriptor
    {
        std::string      id;
        std::string      displayName;
        ToolPropertyKind kind     = ToolPropertyKind::ReadOnlyText;
        bool             enabled  = true;
        bool             readOnly = false;
        std::string      tooltip;

        std::string textValue;
        bool        boolValue  = false;
        float       floatValue = 0.0f;
        int32_t     intValue   = 0;
        uint32_t    uintValue  = 0;

        float                           minFloat   = 0.0f;
        float                           maxFloat   = 1.0f;
        float                           floatStep  = 0.1f;
        bool                            showSlider = false;
        TimelinePlayback                playback   = TimelinePlayback::Paused;
        std::optional<ToolColorChannel> colorChannel;
        int32_t                         minInt   = 0;
        int32_t                         maxInt   = 100;
        int32_t                         intStep  = 1;
        uint32_t                        minUInt  = 0;
        uint32_t                        maxUInt  = 100;
        uint32_t                        uintStep = 1;

        std::vector<gts::ui::UiDropdownOption> enumValues;
        std::map<std::string, uint32_t>        textureChoices;
        ToolCommand                            command;
        std::optional<ToolCommandDialogDesc>   dialog;
    };

    struct ToolPropertySection
    {
        std::string                         title;
        std::string                         collapseKey;
        float                               labelWidth = 0.46f;
        std::vector<ToolPropertyDescriptor> properties;
    };

    ToolPropertyDescriptor
    colorProperty(const std::string& id, std::size_t channel, float value, float minimum = 0, float maximum = 1);

    ToolCommand propertyEditCommand(const std::string& id);

    ToolPropertyDescriptor
    readOnlyProperty(const std::string& id, const std::string& displayName, const std::string& value);

    ToolPropertyDescriptor boolProperty(const std::string& id, const std::string& displayName, bool value);

    ToolPropertyDescriptor floatProperty(
        const std::string& id, const std::string& displayName, float value, float minValue, float maxValue, float step);

    ToolPropertyDescriptor uintProperty(const std::string& id,
                                        const std::string& displayName,
                                        uint32_t           value,
                                        uint32_t           minValue,
                                        uint32_t           maxValue,
                                        uint32_t           step);

} // namespace gts::tools
