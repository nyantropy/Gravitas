#include "UiIconWidget.h"

#include <stdexcept>
#include "GraphicsConstants.h"
#include "IUiResourceProvider.h"
#include "UiSystem.h"

namespace gts::ui
{
    void UiIconWidget::build(UiWidgetContext& context, UiHandle parent, const UiLayoutSpec& layout)
    {
        name.clear();
        rootHandle = context.ui.createNode(context.surface, UiNodeType::Image, parent);
        context.ui.setLayout(context.surface, rootHandle, layout);
        setWidgetState(context, rootHandle, true, false, false);
    }

    void UiIconWidget::sync(UiWidgetContext& context, std::string_view icon, UiColor tint)
    {
        if (name != icon)
        {
            if (!context.resources)
                throw std::runtime_error("UI icons require a resource provider");
            const auto path = GraphicsConstants::ENGINE_RESOURCES + "/icons/" + std::string(icon) + ".svg";
            texture         = context.resources->requestClampedTexture(path);
            if (!texture)
                throw std::runtime_error("Failed to load icon " + path);
            name = icon;
        }
        UiImageData image;
        image.textureID = texture;
        image.tint      = tint;
        image.fitInside = true;
        context.ui.setPayload(context.surface, rootHandle, image);
    }
} // namespace gts::ui
